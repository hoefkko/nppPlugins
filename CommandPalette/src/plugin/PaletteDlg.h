// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The floating palette: a light popup centred over the Notepad++ window with
// a search field and a list. Up/Down/PgUp/PgDn/Tab move, Enter or a click
// runs the selected row, Escape or clicking elsewhere closes it.
//
// A prefix typed at the start ("/d ", ":", ...) turns into a chip at the
// left of the search field: icon + label, with a × to remove it. Backspace
// right after the chip removes it (an empty chip gives back "/" to pick
// another letter), Escape removes the chip and the text first and closes the popup the
// second time.

#pragma once

#include "Palette.h"

#include "Theme.h"

#include <windows.h>

#include <string>
#include <vector>

namespace dp::palette {

class PaletteDlg
{
public:
	explicit PaletteDlg(Palette& p);
	~PaletteDlg();
	PaletteDlg(const PaletteDlg&) = delete;
	PaletteDlg& operator=(const PaletteDlg&) = delete;

	void show(const std::wstring& initialText);
	void close();
	bool isOpen() const noexcept { return _wnd != nullptr; }

private:
	static LRESULT CALLBACK wndProc(HWND, UINT, WPARAM, LPARAM);
	static LRESULT CALLBACK editProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
	static LRESULT CALLBACK listProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
	LRESULT onMessage(UINT msg, WPARAM wParam, LPARAM lParam);

	void createControls();
	void layout();
	void requery();
	void updateGrepTimer();
	void grepStep();
	void setText(const std::wstring& text);
	void setEditText(const std::wstring& text, size_t caret);
	std::wstring fullText() const; // chip prefix + typed text, as parseQuery reads it
	void setScope(bool on, Mode mode);
	void onEditChanged();
	void removeChipByBackspace();
	void removeChip(bool keepText);
	void handleEscape();
	void paintSearchBox(HDC hdc);
	RECT searchBoxRect() const;
	void moveSelection(int delta);
	void selectionChanged(); // live preview of the selected row
	bool completeSelected(); // Tab in /f
	void runSelected();
	void drawItem(const DRAWITEMSTRUCT& dis);
	// Draws text with the characters in `hits` in bold, cut off with "…" when
	// too long. Returns the right edge of what was drawn.
	int drawHighlighted(HDC hdc, const std::wstring& text, const std::vector<int>& hits, RECT rc, COLORREF normal,
	                     COLORREF highlight, UINT ellipsis);
	void releaseGdi();
	std::wstring editText() const;

	Palette& _p;
	std::vector<Item> _items;
	dp::Palette _pal; // theme colours (Theme.h), not the controller
	UINT _dpi = 96;
	HWND _wnd = nullptr;
	HWND _edit = nullptr;
	HWND _list = nullptr;
	HFONT _font = nullptr;
	HFONT _boldFont = nullptr; // matched characters
	HBRUSH _backBrush = nullptr;
	HBRUSH _editBrush = nullptr;
	HBRUSH _listBrush = nullptr;
	int _iconSize = 16;
	int _rowHeight = 20;
	int _textHeight = 16;
	int _pad = 6;
	int _visibleRows = 12;
	bool _closing = false;

	// Scope chip
	bool _hasScope = false;
	Mode _scope = Mode::Actions;
	RECT _chipRect{};      // client coordinates, empty without a chip
	RECT _chipCloseRect{}; // the × inside the chip
	bool _closeHot = false;
	bool _trackingMouse = false;
	bool _settingText = false;   // our own SetWindowText: no chip detection
	bool _eatBackspace = false;  // the WM_CHAR of a Backspace that removed the chip
};

} // namespace dp::palette
