// Log Lexer plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "LogLevels.h"

#include <initializer_list>

namespace dp::loglexer {

namespace {

constexpr bool isLetter(unsigned char c) noexcept
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

// Letters, digits, '_' and every byte of a non-ASCII UTF-8 character.
constexpr bool isWordChar(unsigned char c) noexcept
{
	return isLetter(c) || (c >= '0' && c <= '9') || c == '_' || c >= 0x80;
}

constexpr char lowerAscii(char c) noexcept
{
	return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

// `prefix` is lower case.
constexpr bool startsWithNoCase(std::string_view word, std::string_view prefix) noexcept
{
	if (word.size() < prefix.size())
		return false;
	for (std::size_t i = 0; i < prefix.size(); ++i)
	{
		if (lowerAscii(word[i]) != prefix[i])
			return false;
	}
	return true;
}

constexpr bool isOpener(char c) noexcept
{
	return c == '[' || c == '(' || c == '<' || c == '|';
}

constexpr bool isCloser(char c) noexcept
{
	return c == ']' || c == ')' || c == '>' || c == '|' || c == ':';
}

struct Rule
{
	std::string_view prefix;
	Level level;
};

// A word that begins with one of these is a level word. The Qt names come
// first so that "qCritical" is an error, as in the UDL.
constexpr Rule kWordRules[] = {
	{"qinfo", Level::Info},
	{"qdebug", Level::Debug},
	{"qwarn", Level::Warning},
	{"qcritical", Level::Error},
	{"qfatal", Level::Fatal},
	{"info", Level::Info},
	{"debug", Level::Debug},
	{"warn", Level::Warning},
	{"error", Level::Error},
	{"failure", Level::Error},
	{"critical", Level::Fatal},
	{"fatal", Level::Fatal},
};

// Too common inside other words to count on their own: only next to a bracket.
constexpr Rule kShortRules[] = {
	{"err", Level::Error},
	{"fail", Level::Error},
	{"crit", Level::Fatal},
};

} // namespace

LevelMatch findLevel(std::string_view line) noexcept
{
	const std::size_t n = line.size();
	std::size_t i = 0;
	while (i < n)
	{
		const auto c = static_cast<unsigned char>(line[i]);
		if (!isLetter(c) || (i > 0 && isWordChar(static_cast<unsigned char>(line[i - 1]))))
		{
			++i;
			continue;
		}

		std::size_t end = i;
		while (end < n && isLetter(static_cast<unsigned char>(line[end])))
			++end;
		const std::string_view word = line.substr(i, end - i);
		const char before = i > 0 ? line[i - 1] : '\0';
		const char after = end < n ? line[end] : '\0';
		// The colour includes an opening bracket right before the word, so that
		// "[INFO]" is coloured as a whole.
		const std::size_t start = isOpener(before) ? i - 1 : i;

		for (const Rule& rule : kWordRules)
		{
			if (startsWithNoCase(word, rule.prefix))
				return {rule.level, start};
		}
		for (const Rule& rule : kShortRules)
		{
			if (startsWithNoCase(word, rule.prefix)
				&& (isOpener(before) || (word.size() == rule.prefix.size() && isCloser(after))))
				return {rule.level, start};
		}
		i = end;
	}
	return {};
}

int styleFor(Level level, bool dark) noexcept
{
	if (level == Level::None)
		return kStyleDefault;
	const int first = dark ? kStyleDarkFirst : kStyleLightFirst;
	return first + static_cast<int>(level) - static_cast<int>(Level::Info);
}

Level levelOfStyle(int style) noexcept
{
	for (const int first : {kStyleLightFirst, kStyleDarkFirst})
	{
		if (style >= first && style < first + kStyleLevels)
			return static_cast<Level>(static_cast<int>(Level::Info) + style - first);
	}
	return Level::None;
}

bool isDarkBackground(Color background) noexcept
{
	// Rec. 601 luma, the same weighting as the other plugins' luminance().
	const int luma = (colorRed(background) * 299 + colorGreen(background) * 587 + colorBlue(background) * 114) / 1000;
	return luma < 128;
}

} // namespace dp::loglexer
