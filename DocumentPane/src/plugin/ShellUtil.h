// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Windows shell helpers: clipboard, Explorer, "Open with", file state.

#pragma once

#include <windows.h>
#include <shobjidl.h>

#include <cstdint>
#include <string>
#include <vector>

namespace dp {

// Adds the \\?\ prefix to paths that are too long for the classic Win32 limit.
std::wstring extendedPath(const std::wstring& path);

struct DiskState
{
	bool exists = false;
	bool readOnly = false;       // file attribute
	std::uint64_t created = 0;   // FILETIME as 64-bit
	std::uint64_t lastWrite = 0; // FILETIME as 64-bit
};
DiskState queryDiskState(const std::wstring& path);
// True for UNC paths and mapped network drives (polled less eagerly).
bool isNetworkPath(const std::wstring& path);

std::uint64_t currentFileTime();
// A FILETIME in local time, as the user's short date and time without seconds.
std::wstring formatFileTime(std::uint64_t time);

bool copyTextToClipboard(HWND owner, const std::wstring& text);

// Opens Explorer with the file selected. When the file is gone, opens its
// folder if that still exists.
bool openContainingFolder(const std::wstring& path);

// "Open With" choices for a file (SHAssocEnumHandlers).
struct OpenWithHandler
{
	IAssocHandler* handler = nullptr; // owned
	std::wstring name;
	HBITMAP bitmap = nullptr; // owned, 32-bit premultiplied, for the menu
};
class OpenWithList
{
public:
	~OpenWithList() { clear(); }
	void load(const std::wstring& path, int iconSize);
	void clear();
	const std::vector<OpenWithHandler>& handlers() const { return _handlers; }
	bool invoke(size_t index, const std::wstring& path) const;

private:
	std::vector<OpenWithHandler> _handlers;
};
// Windows' "Choose another app" dialog.
bool showOpenWithDialog(HWND owner, const std::wstring& path);

// A 32-bit premultiplied DIB of an icon, for MENUITEMINFO::hbmpItem.
HBITMAP iconToBitmap(HICON icon, int size);

// A shell data object for a file (CF_HDROP and the shell formats), or nullptr.
IDataObject* createFileDataObject(const std::wstring& path);
// An empty shell data object (for dragging an untitled row inside the list).
IDataObject* createEmptyDataObject();

} // namespace dp
