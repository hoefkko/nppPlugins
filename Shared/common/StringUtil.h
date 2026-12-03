// Shared code for the Notepad++ plugins in this repository (Document Pane, Command Palette)
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <string>
#include <string_view>

namespace dp {

// Case folding used for case-insensitive comparisons of file names and for
// the filter's substring fallback. On Windows this uses the OS (CharLowerBuffW),
// elsewhere std::towlower.
std::wstring foldCase(std::wstring_view s);

// True when `haystack` contains `needle`, ignoring case. An empty needle matches.
bool containsNoCase(std::wstring_view haystack, std::wstring_view needle);

// Path helpers. Notepad++ always reports full paths with backslashes, but
// forward slashes are accepted too.
std::wstring_view fileNameOf(std::wstring_view path) noexcept;
std::wstring_view folderOf(std::wstring_view path) noexcept;

// Notepad++ reports only the tab name (no folder) for a buffer that has no
// file on disk ("new 1", or a renamed untitled tab). A real file always has a
// full path, so the presence of a path separator is the reliable test.
bool isUntitledPath(std::wstring_view path) noexcept;

// UTF-8 <-> UTF-16 conversions (used by the INI file).
std::string toUtf8(std::wstring_view s);
std::wstring fromUtf8(std::string_view s);

} // namespace dp
