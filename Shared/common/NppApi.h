// Shared code for the Notepad++ plugins in this repository (Document Pane, Command Palette)
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// NppApi: a thin wrapper around every SendMessage(nppHandle, NPPM_...) and
// Scintilla call the plugin makes, so that they are in one place.

#pragma once

#include "Types.h"

#include <windows.h>

#include <string>
#include <vector>

#include "PluginInterface.h"
#include "Docking.h"

namespace dp {

// Mirrors NppDarkMode::Colors from Notepad++ (NPPM_GETDARKMODECOLORS).
struct NppDarkColors
{
	COLORREF background = 0;
	COLORREF softerBackground = 0;
	COLORREF hotBackground = 0;
	COLORREF pureBackground = 0;
	COLORREF errorBackground = 0;
	COLORREF text = 0;
	COLORREF darkerText = 0;
	COLORREF disabledText = 0;
	COLORREF linkText = 0;
	COLORREF edge = 0;
	COLORREF hotEdge = 0;
	COLORREF disabledEdge = 0;
};

// A document position as returned by NPPM_GETPOSFROMBUFFERID.
struct DocPos
{
	int view = -1;  // MAIN_VIEW (0) or SUB_VIEW (1); -1 when not open
	int index = -1;
	bool valid() const noexcept { return view >= 0 && index >= 0; }
};

// Status read from Notepad++'s tab bar icon (see tabIconStatus).
enum class TabIconStatus
{
	Unknown,
	Saved,
	Unsaved,
	ReadOnly,
};

class NppApi
{
public:
	void init(const NppData& data) { _data = data; }

	HWND npp() const noexcept { return _data._nppHandle; }
	HWND scintilla(int view) const noexcept { return view == 1 ? _data._scintillaSecondHandle : _data._scintillaMainHandle; }
	// The view (0/1) a Scintilla window belongs to, or -1.
	int viewOfScintilla(HWND hwnd) const noexcept;

	// ---- documents ---------------------------------------------------------
	int currentView() const;
	HWND currentScintilla() const { return scintilla(currentView()); }
	DocId currentBuffer() const;
	// The buffer shown in a view (-1 when the view has no documents).
	DocId visibleBuffer(int view) const;
	// Number of tabs in a view.
	int documentCount(int view) const;
	// False for a hidden view. A hidden view still holds one empty "new N"
	// placeholder document that is not shown to the user.
	bool viewVisible(int view) const;
	// Bit 0 = main view visible, bit 1 = sub view visible.
	unsigned visibleViews() const;
	DocId bufferAt(int view, int index) const;
	// All buffer IDs of both views, in tab order (main view first, without duplicates).
	std::vector<DocId> allBuffers() const;
	// The full path, or the name for untitled documents. Empty with ok=false if the buffer does not exist.
	std::wstring fullPath(DocId id, bool* ok = nullptr) const;
	bool bufferExists(DocId id) const;
	// Position, searching `priorityView` first.
	DocPos position(DocId id, int priorityView) const;
	// Activates a document: in the current view if it is there, else in the other view.
	bool activate(DocId id) const;
	bool activateInView(DocId id, int view) const;
	bool reloadBuffer(DocId id, bool alert) const;
	bool openFile(const std::wstring& path) const;

	void menuCommand(int cmdId) const;

	// Reads the status icon of a buffer's tab (best effort: Notepad++ has no API
	// for the dirty state of a background document). Unknown when not found.
	TabIconStatus tabIconStatus(DocId id) const;

	// ---- Scintilla ----------------------------------------------------------
	LRESULT sci(int view, UINT msg, WPARAM w = 0, LPARAM l = 0) const;
	LRESULT sciCurrent(UINT msg, WPARAM w = 0, LPARAM l = 0) const { return sci(currentView(), msg, w, l); }
	void focusEditor() const;

	// ---- UI integration ------------------------------------------------------
	std::wstring pluginsConfigDir() const;
	bool isDarkMode() const;
	bool darkColors(NppDarkColors& out) const;
	ULONG darkModeSubclassAndTheme(ULONG flags, HWND hwnd) const;
	void setMenuItemCheck(int cmdId, bool checked) const;
	void addToolbarIcon(int cmdId, HBITMAP bmp, HICON icon, HICON iconDark) const;
	void registerDockingDialog(tTbData& data) const;
	void showDockingDialog(HWND hwnd, bool show) const;
	// Makes Notepad++ read the dialog's caption texts again (tTbData::pszAddInfo).
	void updateDockingDialog(HWND hwnd) const;
	void addModelessDialog(HWND hwnd, bool add) const;
	unsigned nppVersion() const; // HIWORD major, LOWORD minor (as NPPM_GETNPPVERSION)

	// Any other NPPM_* message.
	LRESULT send(UINT msg, WPARAM w = 0, LPARAM l = 0) const { return ::SendMessageW(_data._nppHandle, msg, w, l); }

private:

	NppData _data{};
};

} // namespace dp
