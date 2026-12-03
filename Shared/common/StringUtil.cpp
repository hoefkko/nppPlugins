// Shared code for the Notepad++ plugins in this repository (Document Pane, Command Palette)
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "StringUtil.h"

#include <algorithm>
#include <cstdint>
#include <cwctype>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace dp {

std::wstring foldCase(std::wstring_view s)
{
	std::wstring out(s);
#ifdef _WIN32
	if (!out.empty())
		::CharLowerBuffW(out.data(), static_cast<DWORD>(out.size()));
#else
	for (auto& c : out)
		c = static_cast<wchar_t>(std::towlower(static_cast<std::wint_t>(c)));
#endif
	return out;
}

bool containsNoCase(std::wstring_view haystack, std::wstring_view needle)
{
	if (needle.empty())
		return true;
	const std::wstring h = foldCase(haystack);
	const std::wstring n = foldCase(needle);
	return h.find(n) != std::wstring::npos;
}

static size_t lastSeparator(std::wstring_view path) noexcept
{
	const size_t a = path.find_last_of(L"\\/");
	return a;
}

std::wstring_view fileNameOf(std::wstring_view path) noexcept
{
	const size_t pos = lastSeparator(path);
	return pos == std::wstring_view::npos ? path : path.substr(pos + 1);
}

std::wstring_view folderOf(std::wstring_view path) noexcept
{
	const size_t pos = lastSeparator(path);
	return pos == std::wstring_view::npos ? std::wstring_view{} : path.substr(0, pos);
}

bool isUntitledPath(std::wstring_view path) noexcept
{
	return path.find_first_of(L"\\/") == std::wstring_view::npos;
}

std::string toUtf8(std::wstring_view s)
{
	std::string out;
	out.reserve(s.size());
	for (size_t i = 0; i < s.size(); ++i)
	{
		std::uint32_t cp = static_cast<std::uint32_t>(s[i]);
		if constexpr (sizeof(wchar_t) == 2)
		{
			if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < s.size())
			{
				const std::uint32_t lo = static_cast<std::uint32_t>(s[i + 1]);
				if (lo >= 0xDC00 && lo <= 0xDFFF)
				{
					cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
					++i;
				}
			}
		}
		if (cp < 0x80)
			out += static_cast<char>(cp);
		else if (cp < 0x800)
		{
			out += static_cast<char>(0xC0 | (cp >> 6));
			out += static_cast<char>(0x80 | (cp & 0x3F));
		}
		else if (cp < 0x10000)
		{
			out += static_cast<char>(0xE0 | (cp >> 12));
			out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
			out += static_cast<char>(0x80 | (cp & 0x3F));
		}
		else
		{
			out += static_cast<char>(0xF0 | (cp >> 18));
			out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
			out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
			out += static_cast<char>(0x80 | (cp & 0x3F));
		}
	}
	return out;
}

std::wstring fromUtf8(std::string_view s)
{
	std::wstring out;
	out.reserve(s.size());
	size_t i = 0;
	while (i < s.size())
	{
		const auto c = static_cast<unsigned char>(s[i]);
		std::uint32_t cp = 0xFFFD;
		size_t len = 1;
		if (c < 0x80)
			cp = c;
		else if ((c & 0xE0) == 0xC0 && i + 1 < s.size())
		{
			cp = ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(s[i + 1]) & 0x3Fu);
			len = 2;
		}
		else if ((c & 0xF0) == 0xE0 && i + 2 < s.size())
		{
			cp = ((c & 0x0Fu) << 12) | ((static_cast<unsigned char>(s[i + 1]) & 0x3Fu) << 6) |
			     (static_cast<unsigned char>(s[i + 2]) & 0x3Fu);
			len = 3;
		}
		else if ((c & 0xF8) == 0xF0 && i + 3 < s.size())
		{
			cp = ((c & 0x07u) << 18) | ((static_cast<unsigned char>(s[i + 1]) & 0x3Fu) << 12) |
			     ((static_cast<unsigned char>(s[i + 2]) & 0x3Fu) << 6) | (static_cast<unsigned char>(s[i + 3]) & 0x3Fu);
			len = 4;
		}
		i += len;
		if constexpr (sizeof(wchar_t) == 2)
		{
			if (cp >= 0x10000)
			{
				cp -= 0x10000;
				out += static_cast<wchar_t>(0xD800 + (cp >> 10));
				out += static_cast<wchar_t>(0xDC00 + (cp & 0x3FF));
				continue;
			}
		}
		out += static_cast<wchar_t>(cp);
	}
	return out;
}

} // namespace dp
