// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "TextTransforms.h"

#include <algorithm>
#include <cstdint>
#include <unordered_set>

namespace dp::palette::transform {

namespace {

constexpr char kBase64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

int base64Value(char c)
{
	if (c >= 'A' && c <= 'Z')
		return c - 'A';
	if (c >= 'a' && c <= 'z')
		return c - 'a' + 26;
	if (c >= '0' && c <= '9')
		return c - '0' + 52;
	if (c == '+' || c == '-')
		return 62;
	if (c == '/' || c == '_')
		return 63;
	return -1;
}

bool isSpace(char c)
{
	return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

int hexValue(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}

bool isDigit(char c)
{
	return c >= '0' && c <= '9';
}

char lowerAscii(char c)
{
	return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

// A JSON number as written: -?digits(.digits)?([eE][+-]?digits)?
bool isJsonNumber(std::string_view s)
{
	size_t i = 0;
	if (i < s.size() && s[i] == '-')
		++i;
	const size_t intStart = i;
	while (i < s.size() && isDigit(s[i]))
		++i;
	if (i == intStart)
		return false;
	if (i < s.size() && s[i] == '.')
	{
		const size_t fracStart = ++i;
		while (i < s.size() && isDigit(s[i]))
			++i;
		if (i == fracStart)
			return false;
	}
	if (i < s.size() && (s[i] == 'e' || s[i] == 'E'))
	{
		++i;
		if (i < s.size() && (s[i] == '+' || s[i] == '-'))
			++i;
		const size_t expStart = i;
		while (i < s.size() && isDigit(s[i]))
			++i;
		if (i == expStart)
			return false;
	}
	return i == s.size();
}

bool isScalarChar(char c)
{
	return isDigit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '+' || c == '.';
}

std::string joinLines(const std::vector<std::string_view>& lines, std::string_view eol, bool endsWithBreak)
{
	std::string out;
	size_t size = 0;
	for (const auto& l : lines)
		size += l.size() + eol.size();
	out.reserve(size);
	for (size_t i = 0; i < lines.size(); ++i)
	{
		if (i > 0)
			out += eol;
		out += lines[i];
	}
	if (endsWithBreak)
		out += eol;
	return out;
}

} // namespace

bool isValidUtf8(std::string_view s)
{
	size_t i = 0;
	while (i < s.size())
	{
		const auto c = static_cast<unsigned char>(s[i]);
		size_t len = 0;
		std::uint32_t cp = 0;
		if (c < 0x80)
		{
			++i;
			continue;
		}
		if ((c & 0xE0) == 0xC0)
		{
			len = 2;
			cp = c & 0x1Fu;
		}
		else if ((c & 0xF0) == 0xE0)
		{
			len = 3;
			cp = c & 0x0Fu;
		}
		else if ((c & 0xF8) == 0xF0)
		{
			len = 4;
			cp = c & 0x07u;
		}
		else
			return false;
		if (i + len > s.size())
			return false;
		for (size_t k = 1; k < len; ++k)
		{
			const auto cc = static_cast<unsigned char>(s[i + k]);
			if ((cc & 0xC0) != 0x80)
				return false;
			cp = (cp << 6) | (cc & 0x3Fu);
		}
		// no overlong forms, no surrogates, nothing above U+10FFFF
		if ((len == 2 && cp < 0x80) || (len == 3 && cp < 0x800) || (len == 4 && cp < 0x10000) || cp > 0x10FFFF ||
		    (cp >= 0xD800 && cp <= 0xDFFF))
			return false;
		i += len;
	}
	return true;
}

std::string base64Encode(std::string_view bytes)
{
	std::string out;
	out.reserve((bytes.size() + 2) / 3 * 4);
	size_t i = 0;
	for (; i + 3 <= bytes.size(); i += 3)
	{
		const std::uint32_t v = (static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[i])) << 16) |
		                        (static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[i + 1])) << 8) |
		                        static_cast<unsigned char>(bytes[i + 2]);
		out += kBase64[(v >> 18) & 63];
		out += kBase64[(v >> 12) & 63];
		out += kBase64[(v >> 6) & 63];
		out += kBase64[v & 63];
	}
	const size_t rest = bytes.size() - i;
	if (rest == 1)
	{
		const std::uint32_t v = static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[i])) << 16;
		out += kBase64[(v >> 18) & 63];
		out += kBase64[(v >> 12) & 63];
		out += "==";
	}
	else if (rest == 2)
	{
		const std::uint32_t v = (static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[i])) << 16) |
		                        (static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[i + 1])) << 8);
		out += kBase64[(v >> 18) & 63];
		out += kBase64[(v >> 12) & 63];
		out += kBase64[(v >> 6) & 63];
		out += '=';
	}
	return out;
}

std::optional<std::string> base64Decode(std::string_view text)
{
	std::string out;
	out.reserve(text.size() * 3 / 4);
	std::uint32_t buffer = 0;
	int bits = 0;
	size_t symbols = 0;
	bool padding = false;
	for (char c : text)
	{
		if (isSpace(c))
			continue;
		if (c == '=')
		{
			padding = true;
			continue;
		}
		if (padding)
			return std::nullopt; // data after the padding
		const int v = base64Value(c);
		if (v < 0)
			return std::nullopt;
		buffer = (buffer << 6) | static_cast<std::uint32_t>(v);
		bits += 6;
		++symbols;
		if (bits >= 8)
		{
			bits -= 8;
			out += static_cast<char>((buffer >> bits) & 0xFF);
		}
	}
	if (symbols == 0 || symbols % 4 == 1)
		return std::nullopt;
	return out;
}

std::string urlEncode(std::string_view utf8)
{
	static constexpr char kHex[] = "0123456789ABCDEF";
	std::string out;
	out.reserve(utf8.size() * 3);
	for (char ch : utf8)
	{
		const auto c = static_cast<unsigned char>(ch);
		if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' ||
		    c == '.' || c == '~')
			out += ch;
		else
		{
			out += '%';
			out += kHex[c >> 4];
			out += kHex[c & 15];
		}
	}
	return out;
}

std::string urlDecode(std::string_view text)
{
	std::string out;
	out.reserve(text.size());
	for (size_t i = 0; i < text.size(); ++i)
	{
		if (text[i] == '%' && i + 2 < text.size())
		{
			const int hi = hexValue(text[i + 1]);
			const int lo = hexValue(text[i + 2]);
			if (hi >= 0 && lo >= 0)
			{
				out += static_cast<char>(hi * 16 + lo);
				i += 2;
				continue;
			}
		}
		out += text[i];
	}
	return out;
}

std::optional<std::string> formatJson(std::string_view text, bool pretty, std::string_view indent, std::string_view eol)
{
	std::string out;
	out.reserve(text.size() + text.size() / 4);
	std::string stack; // expected closers
	bool afterValue = false; // the last token ended a value: a new value needs a comma first
	bool any = false;

	auto newline = [&] {
		if (!pretty)
			return;
		out += eol;
		for (size_t k = 0; k < stack.size(); ++k)
			out += indent;
	};

	size_t i = 0;
	while (i < text.size())
	{
		const char c = text[i];
		if (isSpace(c))
		{
			++i;
			continue;
		}
		if (c == '"')
		{
			if (afterValue)
				return std::nullopt;
			const size_t start = i++;
			bool closed = false;
			while (i < text.size())
			{
				if (text[i] == '\\')
				{
					i += 2;
					continue;
				}
				if (text[i] == '"')
				{
					closed = true;
					++i;
					break;
				}
				if (text[i] == '\n' || text[i] == '\r')
					return std::nullopt;
				++i;
			}
			if (!closed)
				return std::nullopt;
			out.append(text.substr(start, i - start));
			afterValue = true;
			any = true;
			continue;
		}
		if (c == '{' || c == '[')
		{
			if (afterValue)
				return std::nullopt;
			const char closer = c == '{' ? '}' : ']';
			// "{}" and "[]" stay on one line
			size_t j = i + 1;
			while (j < text.size() && isSpace(text[j]))
				++j;
			if (j < text.size() && text[j] == closer)
			{
				out += c;
				out += closer;
				i = j + 1;
				afterValue = true;
				any = true;
				continue;
			}
			out += c;
			stack.push_back(closer);
			newline();
			afterValue = false;
			any = true;
			++i;
			continue;
		}
		if (c == '}' || c == ']')
		{
			if (stack.empty() || stack.back() != c || !afterValue)
				return std::nullopt;
			stack.pop_back();
			newline();
			out += c;
			afterValue = true;
			++i;
			continue;
		}
		if (c == ',')
		{
			if (stack.empty() || !afterValue)
				return std::nullopt;
			out += ',';
			newline();
			afterValue = false;
			++i;
			continue;
		}
		if (c == ':')
		{
			if (stack.empty() || stack.back() != '}' || !afterValue)
				return std::nullopt;
			out += pretty ? ": " : ":";
			afterValue = false;
			++i;
			continue;
		}
		if (isScalarChar(c))
		{
			if (afterValue)
				return std::nullopt;
			const size_t start = i;
			while (i < text.size() && isScalarChar(text[i]))
				++i;
			const std::string_view word = text.substr(start, i - start);
			if (word != "true" && word != "false" && word != "null" && !isJsonNumber(word))
				return std::nullopt;
			out.append(word);
			afterValue = true;
			any = true;
			continue;
		}
		return std::nullopt;
	}
	if (!stack.empty() || !any || !afterValue)
		return std::nullopt;
	return out;
}

std::vector<std::string_view> splitLines(std::string_view text, bool* endsWithBreak)
{
	std::vector<std::string_view> lines;
	size_t start = 0;
	bool lastBreak = false;
	for (size_t i = 0; i < text.size(); ++i)
	{
		if (text[i] != '\n' && text[i] != '\r')
			continue;
		lines.push_back(text.substr(start, i - start));
		if (text[i] == '\r' && i + 1 < text.size() && text[i + 1] == '\n')
			++i;
		start = i + 1;
		lastBreak = start == text.size();
	}
	if (start < text.size())
		lines.push_back(text.substr(start));
	if (endsWithBreak)
		*endsWithBreak = lastBreak;
	return lines;
}

int naturalCompare(std::string_view a, std::string_view b)
{
	size_t i = 0;
	size_t j = 0;
	while (i < a.size() && j < b.size())
	{
		if (isDigit(a[i]) && isDigit(b[j]))
		{
			// Compare the digit runs as numbers: skip leading zeros, then
			// the longer run is larger, then digit by digit.
			size_t ie = i;
			while (ie < a.size() && isDigit(a[ie]))
				++ie;
			size_t je = j;
			while (je < b.size() && isDigit(b[je]))
				++je;
			size_t ia = i;
			while (ia + 1 < ie && a[ia] == '0')
				++ia;
			size_t jb = j;
			while (jb + 1 < je && b[jb] == '0')
				++jb;
			const size_t la = ie - ia;
			const size_t lb = je - jb;
			if (la != lb)
				return la < lb ? -1 : 1;
			for (size_t k = 0; k < la; ++k)
				if (a[ia + k] != b[jb + k])
					return a[ia + k] < b[jb + k] ? -1 : 1;
			i = ie;
			j = je;
			continue;
		}
		const char ca = lowerAscii(a[i]);
		const char cb = lowerAscii(b[j]);
		if (ca != cb)
			return static_cast<unsigned char>(ca) < static_cast<unsigned char>(cb) ? -1 : 1;
		++i;
		++j;
	}
	if (i < a.size())
		return 1;
	if (j < b.size())
		return -1;
	const int c = a.compare(b);
	return c < 0 ? -1 : c > 0 ? 1 : 0;
}

std::string sortLines(std::string_view text, std::string_view eol, bool descending)
{
	bool endsWithBreak = false;
	std::vector<std::string_view> lines = splitLines(text, &endsWithBreak);
	std::stable_sort(lines.begin(), lines.end(), [descending](std::string_view x, std::string_view y) {
		const int c = naturalCompare(x, y);
		return descending ? c > 0 : c < 0;
	});
	return joinLines(lines, eol, endsWithBreak);
}

std::string removeDuplicateLines(std::string_view text, std::string_view eol)
{
	bool endsWithBreak = false;
	const std::vector<std::string_view> lines = splitLines(text, &endsWithBreak);
	std::unordered_set<std::string_view> seen;
	std::vector<std::string_view> kept;
	kept.reserve(lines.size());
	for (const auto& l : lines)
		if (seen.insert(l).second)
			kept.push_back(l);
	return joinLines(kept, eol, endsWithBreak);
}

} // namespace dp::palette::transform
