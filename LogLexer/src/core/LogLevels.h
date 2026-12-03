// Log Lexer plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The highlighting rules, without any Scintilla or Win32 code (unit-tested):
// which log level a line has, where its colour starts, and which Scintilla
// style that is in the light and the dark colour set.

#pragma once

#include "Types.h"

#include <cstddef>
#include <string_view>

namespace dp::loglexer {

enum class Level
{
	None,
	Info,
	Debug,
	Warning,
	Error,
	Fatal,
};

struct LevelMatch
{
	Level level = Level::None;
	// Byte offset in the line where the colour starts: the level word, or the
	// bracket, parenthesis, < or | right before it.
	std::size_t start = 0;

	explicit operator bool() const noexcept { return level != Level::None; }
};

// Finds the first level word on a line (ASCII case is ignored). From there to
// the end of the line the text gets the level's colour.
//
// A word counts when it starts at a word boundary and begins with
//   info, debug, warn, error, failure, critical, fatal  (so "warning",
//   "errors", "information" count too), or with Qt's qinfo, qdebug, qwarn,
//   qcritical (an error, like Qt's qCritical) or qfatal.
// The short words err, fail and crit only count right after [ ( < | or, as
// the whole word, right before ] ) > | : so "[ERR]", "<crit>", "fail:" and
// "[failed]" count but "fail" in a sentence does not.
LevelMatch findLevel(std::string_view line) noexcept;

// ---- Scintilla styles ----------------------------------------------------------
// Style 0 is the default text. The light colour set uses 1..5 and the dark one
// 11..15, both in plugins\Config\LogLexer.xml, so both can be edited in
// Settings > Style Configurator and the lexer picks one by the editor background.
constexpr int kStyleDefault = 0;
constexpr int kStyleLightFirst = 1;
constexpr int kStyleDarkFirst = 11;
constexpr int kStyleLevels = 5;

// The style for a level in one colour set (kStyleDefault for Level::None).
int styleFor(Level level, bool dark) noexcept;

// The level a style shows, in either set (Level::None for others).
Level levelOfStyle(int style) noexcept;

// True when a background colour (0x00BBGGRR) is dark enough for the dark set.
bool isDarkBackground(Color background) noexcept;

} // namespace dp::loglexer
