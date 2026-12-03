// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What was typed after /f: a folder part (up to the last \ or /) and the
// name being typed in it. "src\pl" lists src\ filtered by "pl"; "pl" lists
// the current document's folder.

#pragma once

#include <string>
#include <string_view>

namespace dp::palette {

struct PathQuery
{
	std::wstring dir;  // as typed, with its trailing separator; empty for the base folder
	std::wstring name; // the part after it
};

PathQuery splitPathQuery(std::wstring_view text);

// C:\..., C:/..., \\server\..., \... (root of the current drive).
bool isAbsolutePath(std::wstring_view path);

// What Tab puts into the box for an entry of the listed folder: the typed
// folder part, the name, and a separator after a folder so the next Tab
// goes on inside it. Uses the separator the user typed last ('\' if none).
std::wstring completePath(const PathQuery& q, std::wstring_view entryName, bool isFolder);

} // namespace dp::palette
