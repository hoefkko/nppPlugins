// Shared code for the Notepad++ plugins in this repository (Document Pane, Command Palette)
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Icons for the list rows, cached per extension and size.

#pragma once

#include <windows.h>

#include <map>
#include <string>
#include <utility>

namespace dp {

class IconCache
{
public:
	explicit IconCache(HINSTANCE hInst) : _hInst(hInst) {}
	~IconCache();
	IconCache(const IconCache&) = delete;
	IconCache& operator=(const IconCache&) = delete;

	void init(HINSTANCE hInst) { _hInst = hInst; }

	// The Windows file-type icon for a file name's extension
	// (SHGetFileInfo with SHGFI_USEFILEATTRIBUTES), cached per extension.
	HICON fileTypeIcon(const std::wstring& fileName, int size);
	// One of the plugin's own icons (IDI_*), cached per size.
	HICON resourceIcon(int id, int size);

	void clear();

private:
	HINSTANCE _hInst = nullptr;
	std::map<std::pair<std::wstring, int>, HICON> _fileIcons;
	std::map<std::pair<int, int>, HICON> _resIcons;
};

} // namespace dp
