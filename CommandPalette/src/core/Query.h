// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Splits what the user typed into a mode (by prefix) and the search text.
//
//   (no prefix)  menu commands
//   /d text      open documents
//   :42 :42:10   go to line (and column); ":" alone shows the position
//   /f path      files in the current document's folder, or a typed path
//   /l text      languages (incl. user-defined)
//   /s text      sessions
//   /b text      bookmarked lines of the current document
//   /g text      search the current document
//   /t text      text transforms on the selection
//   /r text      recently closed files
//   /?           list of prefixes

#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace dp::palette {

enum class Mode
{
	Actions,
	Documents,
	GoTo,
	Files,
	Language,
	Session,
	Bookmark,
	Grep,
	Transform,
	Recent,
	Help,
};

struct Query
{
	Mode mode = Mode::Actions;
	std::wstring text; // the search text after the prefix, trimmed at the start

	// GoTo only
	bool goToValid = false;   // ":" alone, ":N" or ":N:C"
	bool hasLine = false;
	bool hasColumn = false;
	long long line = 0;   // 1-based
	long long column = 0; // 1-based
};

Query parseQuery(std::wstring_view input);

struct PrefixInfo
{
	const wchar_t* prefix; // as typed, e.g. L"/d "
	Mode mode;
};

// The prefixes in the order /? lists them.
const std::vector<PrefixInfo>& prefixes();

// Scope chips: a prefix at the very start of the text turns into a chip in
// the search field as soon as it is typed: "/d" (a known letter, a space
// after it is taken along), ":" and "/?".
struct ScopeMatch
{
	bool found = false;
	Mode mode = Mode::Actions;
	size_t length = 0; // characters of the text the prefix takes
};
ScopeMatch matchScopePrefix(std::wstring_view text);

// What the chip stands for in the query: "/d ", ":", "/?", ...
std::wstring scopePrefix(Mode mode);

// The text Backspace puts back when it removes an empty chip, so a wrong
// prefix can be corrected by typing another letter: "/" (which lists the
// prefixes). Empty for ":", which would turn into a chip again at once.
std::wstring scopeUndoText(Mode mode);

} // namespace dp::palette
