// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Turning Win32 menu item texts into what the palette shows.

#pragma once

#include <string>
#include <string_view>

namespace dp::palette {

struct MenuText
{
	std::wstring name;     // "&Save\tCtrl+S" -> "Save"
	std::wstring shortcut; //                 -> "Ctrl+S"
};

// Removes accelerator markers ("&&" stays a literal "&") and splits off the
// shortcut after the tab.
MenuText splitMenuText(std::wstring_view text);

// A recent-file menu entry (already passed through splitMenuText), such as
// "1: C:\dir\file.txt" or "10: file.txt", without its number.
std::wstring stripRecentFileNumber(std::wstring_view text);

} // namespace dp::palette
