// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// DocumentPaneDlg: the docking panel. Toolbar, filter field and a virtual
// (owner-data) list view that draws its rows itself. It reads from the
// Controller's model and sends every action back through the Controller.

#pragma once

#include "DockingDlgInterface.h"

#include "Types.h"

#include "DragDrop.h"
#include "ShellUtil.h"
#include "Theme.h"

#include <commctrl.h>

#include <string>

namespace dp {

class Controller;
struct Document;

class DocumentPaneDlg final : public DockingDlgInterface
{
public:
	explicit DocumentPaneDlg(Controller& controller);
	~DocumentPaneDlg() override;

	// Creates the dialog and registers it with Notepad++'s docking manager.
	void createPanel(int menuCmdId, int funcItemIndex);
	bool isPanelVisible() const;
	void showPanel(bool show);

	// Coalesced refresh (RefreshFlags from Controller.h).
	void requestRefresh(unsigned flags);

	// "Show Active Document": select it, scroll to it, focus the list.
	void showActiveAndFocus();
	void focusFilter(); // focus the filter field with its text selected

protected:
	INT_PTR CALLBACK run_dlgProc(UINT message, WPARAM wParam, LPARAM lParam) override;

private:
	// setup
	void onInitDialog();
	void createChildren();
	void applyDpi();
	void rebuildToolbarImages();
	void applyTheme(bool themeChildren);
	void layout();

	// refresh
	void processRefresh();
	void syncRows();
	void updateCount();                     // the number of documents after the panel title
	void selectRow(int row, bool ensureVisible);
	void showSelection(bool ensureVisible); // paints _selection / _selected into the list
	void selectUntitled();                  // selects every untitled row that is shown
	void captureSelection();                // reads the list's selection after a user change
	std::vector<DocId> selectedDocuments() const; // visible selected rows, top to bottom
	void closeSelected();
	void selectActive(bool ensureVisible);

	// drawing
	LRESULT onListCustomDraw(NMLVCUSTOMDRAW* cd);
	void drawRow(HDC hdc, int row, const RECT& rc);
	void drawSeparator(HDC hdc, const RECT& rc);
	void drawCloseButton(HDC hdc, const RECT& rc, bool hot, COLORREF glyph);
	LRESULT onToolbarCustomDraw(NMTBCUSTOMDRAW* cd);
	RECT rowRect(int row) const;
	RECT closeButtonRect(int row) const;
	int rowAt(POINT clientPt) const;        // the document row at a point, -1 for none and for the separator
	int displayRowAt(POINT clientPt) const; // the same, separator row included
	bool isSeparatorRow(int row) const;
	void stepOffSeparator(bool up);         // keyboard: moves the focus on from the separator row
	void fitColumn();
	void clearHover();
	void invalidateRow(int row);

	// notifications / input
	INT_PTR onNotify(NMHDR* hdr);
	std::wstring tooltipDetails(const Document& d) const; // the lines below the path
	void onCommand(int id, int code);
	void onFilterChanged();
	void activateRow(int row);
	void onContextMenu(POINT screenPt, int row);
	void runContextCommand(int cmd, DocId doc);
	void beginDrag(int row);
	bool dragOver(POINT clientPt);
	void dragLeave();
	void dragDrop(POINT clientPt);

	static LRESULT CALLBACK listSubclassProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
	static LRESULT CALLBACK filterSubclassProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
	LRESULT listProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
	LRESULT filterProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

	DocId docAt(int row) const;

	Controller& _c;
	tTbData _data{};
	HWND _toolbar = nullptr;
	HWND _filter = nullptr;
	HWND _filterClear = nullptr;
	HWND _list = nullptr;
	HIMAGELIST _tbImages = nullptr;
	HIMAGELIST _rowImages = nullptr; // only sets the row height
	HFONT _font = nullptr;
	HFONT _boldFont = nullptr; // names of documents with unsaved changes
	HBRUSH _panelBrush = nullptr;
	HBRUSH _editBrush = nullptr;
	HICON _tabIcon = nullptr;
	// Text after the title ("37", "5 of 37"). Notepad++ keeps the pointer it got
	// when the panel was registered, so the text is changed in place.
	wchar_t _addInfo[48]{};
	Palette _pal;

	UINT _dpi = 96;
	int _iconSize = 16;
	int _rowHeight = 20;
	int _closeSize = 16;
	int _toolbarHeight = 0;

	DocId _selected = kNoDoc; // the focused row's document (keyboard selection can differ from the active one)
	std::vector<DocId> _selection; // selected documents (Ctrl/Shift+click); empty = just _selected
	DocId _shownActive = kNoDoc;   // active document when the selection was last reset
	int _hotRow = -1;
	bool _hotClose = false;
	int _pressedCloseRow = -1;
	bool _ignoreSelChange = false;
	bool _tracking = false;

	unsigned _pendingFlags = 0;
	bool _refreshPosted = false;
	bool _fitPosted = false; // WM_DP_FITCOLUMN is in the message queue

	// drag and drop
	ListDropTarget* _dropTarget = nullptr;
	bool _oleInitialized = false;
	DocId _dragDoc = kNoDoc;
	int _insertIndex = -1;
	std::pair<int, int> _dropRange{ 0, 0 }; // insertion indices allowed for the dragged row
	ULONGLONG _lastAutoScroll = 0;

	OpenWithList _openWith;
	std::wstring _filterText;
};

} // namespace dp
