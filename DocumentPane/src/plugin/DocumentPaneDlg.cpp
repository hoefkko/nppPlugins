// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "DocumentPaneDlg.h"

#include "Controller.h"
#include "Strings.h"
#include "resource.h"

#include "menuCmdID.h"

#include <windowsx.h>

#include <algorithm>
#include <cwchar>

#ifndef WM_DPICHANGED_AFTERPARENT
#define WM_DPICHANGED_AFTERPARENT 0x02E3
#endif

namespace dp {

namespace {

constexpr UINT WM_DP_REFRESH = WM_APP + 10;
constexpr UINT WM_DP_FITCOLUMN = WM_APP + 11;
constexpr UINT_PTR kSubclassId = 0x44504E31; // 'DPN1'
constexpr UINT_PTR kHoverTimerId = 0x44504E48; // 'DPNH': hover check while the cursor is over a tooltip

// Notepad++ dark mode flags for NPPM_DARKMODESUBCLASSANDTHEME. The panel does
// not let Notepad++ subclass the dialog itself (dmfSubclassParent), because
// that subclass answers the list's NM_CUSTOMDRAW and the rows are drawn here.
constexpr ULONG dmfSubclassChildren = 0x00000002UL;
constexpr ULONG dmfSetThemeChildren = 0x00000004UL;

// Context menu command IDs
enum : UINT
{
	ID_CTX_OPENWITH_FIRST = 100,
	ID_CTX_OPENWITH_LAST = 199,
	ID_CTX_OPENWITH_OTHER = 200,
	ID_CTX_OPEN,
	ID_CTX_COPYLOCATION,
	ID_CTX_RENAME,
	ID_CTX_DELETE,
	ID_CTX_RELOAD,
	ID_CTX_OPENFOLDER,
	ID_CTX_CLOSE,
	ID_CTX_CLOSEOTHER,
	ID_CTX_PRINT,
	ID_CTX_SORT_NAME,
	ID_CTX_SORT_PATH,
	ID_CTX_SORT_OPENING,
	ID_CTX_SORT_LASTEDIT,
	ID_CTX_SORT_CUSTOM,
	ID_CTX_SORT_TAB,
	ID_CTX_UNTITLEDFIRST,
	ID_CTX_CLEARHISTORY,
	ID_CTX_CLOSESELECTED,
	ID_CTX_SAVESELECTED,
	ID_CTX_COPYLOCATIONS,
	ID_CTX_MOVETOOTHERVIEW,    // the multiple selection
	ID_CTX_MOVEONETOOTHERVIEW, // the clicked document
	ID_CTX_SELECTUNTITLED,
	ID_CTX_CLOSEUNTITLED,
};

struct ToolbarButton
{
	int id;
	int iconLight;
	int iconDark;
	const wchar_t* tip;
};

const ToolbarButton kButtons[] = {
	{ IDC_TB_NEW, IDI_NEW_L, IDI_NEW_D, str::TipNew },
	{ IDC_TB_OPEN, IDI_OPEN_L, IDI_OPEN_D, str::TipOpen },
	{ 0, 0, 0, nullptr },
	{ IDC_TB_SAVE, IDI_SAVE_L, IDI_SAVE_D, str::TipSave },
	{ IDC_TB_SAVEAS, IDI_SAVEAS_L, IDI_SAVEAS_D, str::TipSaveAs },
	{ 0, 0, 0, nullptr },
	{ IDC_TB_PREV, IDI_PREV_L, IDI_PREV_D, str::TipPrevious },
	{ IDC_TB_NEXT, IDI_NEXT_L, IDI_NEXT_D, str::TipNext },
	{ IDC_TB_SHOWACTIVE, IDI_SHOWACTIVE_L, IDI_SHOWACTIVE_D, str::TipShowActive },
};

void setDlgResult(HWND hwnd, LRESULT result)
{
	::SetWindowLongPtrW(hwnd, DWLP_MSGRESULT, result);
}

HBRUSH replaceBrush(HBRUSH& brush, COLORREF color)
{
	if (brush)
		::DeleteObject(brush);
	brush = ::CreateSolidBrush(color);
	return brush;
}

} // namespace

DocumentPaneDlg::DocumentPaneDlg(Controller& controller) : DockingDlgInterface(IDD_DOCUMENTPANE), _c(controller) {}

DocumentPaneDlg::~DocumentPaneDlg()
{
	// The window itself is destroyed by Notepad++ (see WM_DESTROY below).
	if (_tbImages)
		::ImageList_Destroy(_tbImages);
	if (_rowImages)
		::ImageList_Destroy(_rowImages);
	if (_font)
		::DeleteObject(_font);
	if (_boldFont)
		::DeleteObject(_boldFont);
	if (_panelBrush)
		::DeleteObject(_panelBrush);
	if (_editBrush)
		::DeleteObject(_editBrush);
	if (_tabIcon)
		::DestroyIcon(_tabIcon);
}

// ---------------------------------------------------------------------------
// Creation and docking
// ---------------------------------------------------------------------------

void DocumentPaneDlg::createPanel(int /*menuCmdId*/, int funcItemIndex)
{
	init(_c.hInst(), _c.api().npp());
	const HRESULT hr = ::OleInitialize(nullptr);
	_oleInitialized = SUCCEEDED(hr);

	create(&_data);
	_pluginName = str::PanelTitle;
	::SetWindowTextW(_hSelf, str::PanelTitle);

	const UINT dpi = dpiForWindow(_c.api().npp());
	const int tabIconSize = systemMetricForDpi(SM_CXSMICON, dpi);
	::LoadIconWithScaleDown(_hInst, MAKEINTRESOURCEW(_c.api().isDarkMode() ? IDI_PANE_D : IDI_PANE_L), tabIconSize,
	                        tabIconSize, &_tabIcon);

	_data.pszName = _pluginName.c_str();
	_data.dlgID = funcItemIndex;
	_data.uMask = DWS_DF_CONT_LEFT | DWS_ICONTAB | DWS_ADDINFO | DWS_USEOWNDARKMODE;
	_data.hIconTab = _tabIcon;
	_data.pszAddInfo = _addInfo;
	_data.pszModuleName = getPluginFileName();
	_c.api().registerDockingDialog(_data);
	// Let Notepad++ route keyboard messages through IsDialogMessage for the
	// panel, so keys such as Ctrl+A / Ctrl+F reach the panel's controls instead
	// of being taken by Notepad++'s accelerators while the panel has the focus.
	_c.api().addModelessDialog(_hSelf, true);
}

bool DocumentPaneDlg::isPanelVisible() const
{
	return _hSelf && isVisible();
}

void DocumentPaneDlg::showPanel(bool show)
{
	if (!_hSelf)
		return;
	display(show);
	if (show)
		requestRefresh(kRefreshRows | kRefreshSelection | kRefreshRepaint);
}

void DocumentPaneDlg::onInitDialog()
{
	createChildren();
	_c.api().darkModeSubclassAndTheme(dmfSubclassChildren | dmfSetThemeChildren, _hSelf);
	applyDpi();
	applyTheme(false);
	layout();
	requestRefresh(kRefreshRows | kRefreshSelection | kRefreshRepaint);
}

void DocumentPaneDlg::createChildren()
{
	_toolbar = ::CreateWindowExW(0, TOOLBARCLASSNAMEW, nullptr,
	                             WS_CHILD | WS_VISIBLE | TBSTYLE_FLAT | TBSTYLE_TOOLTIPS | TBSTYLE_TRANSPARENT |
	                                 CCS_NODIVIDER | CCS_NOPARENTALIGN | CCS_NORESIZE,
	                             0, 0, 0, 0, _hSelf, reinterpret_cast<HMENU>(IDC_TOOLBAR), _hInst, nullptr);
	::SendMessageW(_toolbar, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
	::SendMessageW(_toolbar, TB_SETEXTENDEDSTYLE, 0, TBSTYLE_EX_DOUBLEBUFFER);
	{
		TBBUTTON buttons[std::size(kButtons)]{};
		int image = 0;
		for (size_t i = 0; i < std::size(kButtons); ++i)
		{
			if (kButtons[i].id == 0)
			{
				buttons[i].fsStyle = BTNS_SEP;
				continue;
			}
			buttons[i].iBitmap = image++;
			buttons[i].idCommand = kButtons[i].id;
			buttons[i].fsState = TBSTATE_ENABLED;
			buttons[i].fsStyle = BTNS_BUTTON;
		}
		::SendMessageW(_toolbar, TB_ADDBUTTONSW, std::size(kButtons), reinterpret_cast<LPARAM>(buttons));
	}

	_filter = ::CreateWindowExW(WS_EX_CLIENTEDGE, WC_EDITW, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 0, 0,
	                            0, 0, _hSelf, reinterpret_cast<HMENU>(IDC_FILTER), _hInst, nullptr);
	::SendMessageW(_filter, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(str::FilterCue));
	::SetWindowSubclass(_filter, filterSubclassProc, kSubclassId, reinterpret_cast<DWORD_PTR>(this));

	_filterClear = ::CreateWindowExW(0, WC_BUTTONW, L"×", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_DISABLED, 0, 0,
	                                 0, 0, _hSelf, reinterpret_cast<HMENU>(IDC_FILTERCLEAR), _hInst, nullptr);

	_list = ::CreateWindowExW(0, WC_LISTVIEWW, L"",
	                          WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_OWNERDATA |
	                              LVS_SHOWSELALWAYS | LVS_NOCOLUMNHEADER,
	                          0, 0, 0, 0, _hSelf, reinterpret_cast<HMENU>(IDC_LIST), _hInst, nullptr);
	ListView_SetExtendedListViewStyle(_list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_INFOTIP);
	LVCOLUMNW col{};
	col.mask = LVCF_WIDTH;
	col.cx = 100;
	ListView_InsertColumn(_list, 0, &col);
	::SetWindowSubclass(_list, listSubclassProc, kSubclassId, reinterpret_cast<DWORD_PTR>(this));
	if (HWND tip = ListView_GetToolTips(_list))
		::SendMessageW(tip, TTM_SETMAXTIPWIDTH, 0, 2000); // allow tooltips of several lines

	// Tooltip for the clear button.
	if (HWND tip = ::CreateWindowExW(0, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP, 0, 0, 0, 0, _hSelf, nullptr,
	                                 _hInst, nullptr))
	{
		TOOLINFOW ti{};
		ti.cbSize = sizeof(ti);
		ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
		ti.hwnd = _hSelf;
		ti.uId = reinterpret_cast<UINT_PTR>(_filterClear);
		ti.lpszText = const_cast<wchar_t*>(str::FilterClearTip);
		::SendMessageW(tip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&ti));
	}

	if (_oleInitialized)
	{
		ListDropCallbacks cb;
		cb.internalOver = [this](POINT pt) { return dragOver(pt); };
		cb.internalLeave = [this] { dragLeave(); };
		cb.internalDrop = [this](POINT pt) { dragDrop(pt); };
		cb.isInternalDrag = [this] { return _dragDoc != kNoDoc; };
		cb.dropFiles = [this](const std::vector<std::wstring>& files) { _c.openFiles(files); };
		_dropTarget = new ListDropTarget(_list, std::move(cb));
		if (FAILED(::RegisterDragDrop(_list, _dropTarget)))
		{
			_dropTarget->Release();
			_dropTarget = nullptr;
		}
	}
}

void DocumentPaneDlg::applyDpi()
{
	_dpi = dpiForWindow(_hSelf);
	_iconSize = systemMetricForDpi(SM_CXSMICON, _dpi);

	if (_font)
		::DeleteObject(_font);
	_font = createUiFont(_dpi);
	if (_boldFont)
		::DeleteObject(_boldFont);
	_boldFont = createBoldFont(_font);
	for (HWND h : { _filter, _filterClear, _list, _toolbar })
		::SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(_font), TRUE);

	HDC hdc = ::GetDC(_hSelf);
	HGDIOBJ old = ::SelectObject(hdc, _font);
	TEXTMETRICW tm{};
	::GetTextMetricsW(hdc, &tm);
	::SelectObject(hdc, old);
	::ReleaseDC(_hSelf, hdc);

	_rowHeight = std::max(_iconSize, static_cast<int>(tm.tmHeight)) + scaleForDpi(6, _dpi);
	_closeSize = std::min(_rowHeight - scaleForDpi(2, _dpi), scaleForDpi(16, _dpi));

	// A 1-pixel-wide image list is the standard way to set a report view's row height.
	if (_rowImages)
		::ImageList_Destroy(_rowImages);
	_rowImages = ::ImageList_Create(1, _rowHeight, ILC_COLOR32, 1, 0);
	ListView_SetImageList(_list, _rowImages, LVSIL_SMALL);

	rebuildToolbarImages();
}

void DocumentPaneDlg::rebuildToolbarImages()
{
	const int size = scaleForDpi(16, _dpi);
	HIMAGELIST il = ::ImageList_Create(size, size, ILC_COLOR32 | ILC_MASK, static_cast<int>(std::size(kButtons)), 0);
	for (const auto& b : kButtons)
	{
		if (b.id == 0)
			continue;
		HICON icon = nullptr;
		::LoadIconWithScaleDown(_hInst, MAKEINTRESOURCEW(_pal.dark ? b.iconDark : b.iconLight), size, size, &icon);
		::ImageList_AddIcon(il, icon);
		if (icon)
			::DestroyIcon(icon);
	}
	::SendMessageW(_toolbar, TB_SETIMAGELIST, 0, reinterpret_cast<LPARAM>(il));
	if (_tbImages)
		::ImageList_Destroy(_tbImages);
	_tbImages = il;
	const int pad = scaleForDpi(7, _dpi);
	::SendMessageW(_toolbar, TB_SETBUTTONSIZE, 0, MAKELPARAM(size + pad, size + pad));
	::SendMessageW(_toolbar, TB_AUTOSIZE, 0, 0);
	const auto bs = static_cast<DWORD>(::SendMessageW(_toolbar, TB_GETBUTTONSIZE, 0, 0));
	_toolbarHeight = HIWORD(bs);
}

void DocumentPaneDlg::applyTheme(bool themeChildren)
{
	if (themeChildren)
		_c.api().darkModeSubclassAndTheme(dmfSetThemeChildren, _hSelf);
	_pal = computePalette(_c.api());
	replaceBrush(_panelBrush, _pal.panelBack);
	replaceBrush(_editBrush, _pal.editBack);
	ListView_SetBkColor(_list, _pal.listBack);
	ListView_SetTextBkColor(_list, _pal.listBack);
	ListView_SetTextColor(_list, _pal.listText);
	rebuildToolbarImages();
	::InvalidateRect(_hSelf, nullptr, TRUE);
	::RedrawWindow(_hSelf, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
}

void DocumentPaneDlg::layout()
{
	if (!_hSelf)
		return;
	RECT rc{};
	::GetClientRect(_hSelf, &rc);
	const int w = rc.right - rc.left;
	const int h = rc.bottom - rc.top;
	const int margin = scaleForDpi(2, _dpi);
	int y = margin;

	const bool showToolbar = _c.settings().showToolbar;
	::ShowWindow(_toolbar, showToolbar ? SW_SHOW : SW_HIDE);
	if (showToolbar)
	{
		::MoveWindow(_toolbar, margin, y, w - 2 * margin, _toolbarHeight, TRUE);
		y += _toolbarHeight + margin;
	}

	HDC hdc = ::GetDC(_hSelf);
	HGDIOBJ old = ::SelectObject(hdc, _font);
	TEXTMETRICW tm{};
	::GetTextMetricsW(hdc, &tm);
	::SelectObject(hdc, old);
	::ReleaseDC(_hSelf, hdc);
	const int editH = tm.tmHeight + scaleForDpi(8, _dpi);
	const int clearW = editH;
	::MoveWindow(_filter, margin, y, std::max(0, w - 3 * margin - clearW), editH, TRUE);
	::MoveWindow(_filterClear, w - margin - clearW, y, clearW, editH, TRUE);
	y += editH + margin;

	::MoveWindow(_list, 0, y, w, std::max(0, h - y), TRUE);
	fitColumn();
}

// ---------------------------------------------------------------------------
// Refresh
// ---------------------------------------------------------------------------

void DocumentPaneDlg::requestRefresh(unsigned flags)
{
	_pendingFlags |= flags;
	if (!_refreshPosted && _hSelf)
	{
		_refreshPosted = true;
		::PostMessageW(_hSelf, WM_DP_REFRESH, 0, 0);
	}
}

void DocumentPaneDlg::processRefresh()
{
	_refreshPosted = false;
	if (_c.isBusy() || !_hSelf)
		return; // the controller requests a full refresh when it is done
	if (dpiForWindow(_hSelf) != _dpi)
		_pendingFlags |= kRefreshTheme; // moved to a monitor with another DPI while hidden
	const unsigned flags = _pendingFlags;
	_pendingFlags = 0;

	if (flags & kRefreshTheme)
	{
		applyDpi();
		applyTheme(true);
		layout();
	}
	if (flags & kRefreshLayout)
		layout();
	if (flags & (kRefreshRows | kRefreshTheme))
		syncRows();
	if (flags & kRefreshSelection)
		selectActive(true);
	if (flags & (kRefreshRepaint | kRefreshRows | kRefreshTheme))
		::InvalidateRect(_list, nullptr, FALSE);
}

DocId DocumentPaneDlg::docAt(int row) const
{
	return row < 0 ? kNoDoc : _c.list().displayAt(static_cast<size_t>(row));
}

void DocumentPaneDlg::syncRows()
{
	DocumentList& list = _c.list();
	list.rebuildIfNeeded();
	// Owner-data list: only the count changes; rows are drawn from the model.
	// NOINVALIDATEALL/NOSCROLL keep the scroll position and avoid flicker.
	ListView_SetItemCountEx(_list, static_cast<int>(list.displayCount()), LVSICF_NOINVALIDATEALL | LVSICF_NOSCROLL);
	fitColumn(); // the vertical scroll bar may have appeared or gone
	if (_hotRow >= static_cast<int>(list.displayCount()))
		_hotRow = -1;
	showSelection(false);
	updateCount();
}

void DocumentPaneDlg::updateCount()
{
	const int shown = static_cast<int>(_c.list().size());
	const int all = static_cast<int>(_c.model().size());
	wchar_t text[std::size(_addInfo)]{};
	if (_c.list().filter().empty())
		::swprintf_s(text, str::PanelCountFmt, all);
	else
		::swprintf_s(text, str::PanelCountFilteredFmt, shown, all);
	if (::wcscmp(text, _addInfo) == 0)
		return;
	::wcscpy_s(_addInfo, text);
	_c.api().updateDockingDialog(_hSelf);
}

void DocumentPaneDlg::selectRow(int row, bool ensureVisible)
{
	_ignoreSelChange = true;
	ListView_SetItemState(_list, -1, 0, LVIS_SELECTED);
	if (row >= 0)
	{
		ListView_SetItemState(_list, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
		if (ensureVisible)
			ListView_EnsureVisible(_list, row, FALSE);
	}
	_ignoreSelChange = false;
}

void DocumentPaneDlg::selectActive(bool ensureVisible)
{
	_c.list().rebuildIfNeeded();
	const DocId active = _c.activeDocument();
	_selection.erase(std::remove_if(_selection.begin(), _selection.end(),
	                                [this](DocId id) { return !_c.model().contains(id); }),
	                 _selection.end());
	if (_selection.size() > 1 && active == _shownActive)
	{
		// Rows were added, removed or re-sorted: keep the multiple selection.
		showSelection(false);
		return;
	}
	_shownActive = active;
	_selected = active;
	_selection.clear(); // a new active document ends a multiple selection
	// A filtered-out active document leaves the list without a selection.
	selectRow(_c.list().displayRowOf(_selected), ensureVisible);
}

void DocumentPaneDlg::showSelection(bool ensureVisible)
{
	if (_selection.size() <= 1)
	{
		selectRow(_c.list().displayRowOf(_selected), ensureVisible);
		return;
	}
	const DocumentList& list = _c.list();
	_ignoreSelChange = true;
	ListView_SetItemState(_list, -1, 0, LVIS_SELECTED);
	for (DocId id : _selection)
	{
		const int row = list.displayRowOf(id);
		if (row >= 0)
			ListView_SetItemState(_list, row, LVIS_SELECTED, LVIS_SELECTED);
	}
	const int focus = list.displayRowOf(_selected);
	if (focus >= 0)
	{
		ListView_SetItemState(_list, focus, LVIS_FOCUSED, LVIS_FOCUSED);
		if (ensureVisible)
			ListView_EnsureVisible(_list, focus, FALSE);
	}
	_ignoreSelChange = false;
}

void DocumentPaneDlg::selectUntitled()
{
	std::vector<DocId> untitled;
	for (DocId id : _c.list().rows())
	{
		const Document* d = _c.model().find(id);
		if (d && d->untitled)
			untitled.push_back(id);
	}
	if (untitled.empty())
		return;
	// Like a selection made with Ctrl+click: the active document stays active.
	// The list gets the focus, so Delete and the menu key act on the selection.
	_selected = untitled.front();
	_selection = std::move(untitled);
	showSelection(true);
	::SetFocus(_list);
}

void DocumentPaneDlg::captureSelection()
{
	if (_ignoreSelChange)
		return;
	_selection.clear();
	int row = -1;
	while ((row = ListView_GetNextItem(_list, row, LVNI_SELECTED)) >= 0)
		if (const DocId id = docAt(row); id != kNoDoc)
			_selection.push_back(id);
	const int focus = ListView_GetNextItem(_list, -1, LVNI_FOCUSED);
	if (focus >= 0)
		_selected = docAt(focus);
	else if (_selection.size() == 1)
		_selected = _selection.front();
}

std::vector<DocId> DocumentPaneDlg::selectedDocuments() const
{
	std::vector<DocId> out;
	int row = -1;
	while ((row = ListView_GetNextItem(_list, row, LVNI_SELECTED)) >= 0)
		if (const DocId id = docAt(row); id != kNoDoc)
			out.push_back(id);
	return out;
}

void DocumentPaneDlg::closeSelected()
{
	const std::vector<DocId> docs = selectedDocuments();
	if (docs.empty())
		return;
	_selection.clear(); // after closing, the active document is the selection again
	_c.closeDocuments(docs);
}

void DocumentPaneDlg::focusFilter()
{
	if (!_filter)
		return;
	::SetFocus(_filter);
	::SendMessageW(_filter, EM_SETSEL, 0, -1);
}

void DocumentPaneDlg::showActiveAndFocus()
{
	syncRows();
	_selection.clear();
	selectActive(true);
	::SetFocus(_list);
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

RECT DocumentPaneDlg::rowRect(int row) const
{
	RECT rc{};
	ListView_GetItemRect(_list, row, &rc, LVIR_BOUNDS);
	RECT client{};
	::GetClientRect(_list, &client);
	rc.left = client.left;
	rc.right = client.right;
	return rc;
}

RECT DocumentPaneDlg::closeButtonRect(int row) const
{
	const RECT rc = rowRect(row);
	const int margin = scaleForDpi(3, _dpi);
	RECT b{};
	b.right = rc.right - margin;
	b.left = b.right - _closeSize;
	b.top = rc.top + (rc.bottom - rc.top - _closeSize) / 2;
	b.bottom = b.top + _closeSize;
	return b;
}

int DocumentPaneDlg::rowAt(POINT clientPt) const
{
	// The separator is not a row to hover, click or open a menu on.
	const int row = displayRowAt(clientPt);
	return isSeparatorRow(row) ? -1 : row;
}

bool DocumentPaneDlg::isSeparatorRow(int row) const
{
	return row >= 0 && row == _c.list().separatorDisplayRow();
}

int DocumentPaneDlg::displayRowAt(POINT clientPt) const
{
	// Computed from the row geometry instead of LVM_HITTEST: the list view's
	// hit test ends at the column's right edge, which can lag behind the client
	// width (scroll bar shown or hidden), so the end of a row could miss.
	RECT client{};
	::GetClientRect(_list, &client);
	if (!::PtInRect(&client, clientPt))
		return -1;
	const int count = static_cast<int>(_c.list().displayCount());
	if (count <= 0)
		return -1;
	const int top = ListView_GetTopIndex(_list);
	RECT first{};
	if (top < 0 || top >= count || !ListView_GetItemRect(_list, top, &first, LVIR_BOUNDS))
		return -1;
	const int height = first.bottom - first.top;
	if (height <= 0 || clientPt.y < first.top)
		return -1;
	const int row = top + (clientPt.y - first.top) / height;
	return row < count ? row : -1;
}

void DocumentPaneDlg::fitColumn()
{
	if (!_list)
		return;
	RECT rc{};
	::GetClientRect(_list, &rc);
	const int width = std::max<int>(rc.right - rc.left, 10);
	if (ListView_GetColumnWidth(_list, 0) != width)
		ListView_SetColumnWidth(_list, 0, width);
}

void DocumentPaneDlg::clearHover()
{
	if (_hotRow < 0 && !_hotClose)
		return;
	invalidateRow(_hotRow);
	_hotRow = -1;
	_hotClose = false;
}

void DocumentPaneDlg::invalidateRow(int row)
{
	if (row < 0)
		return;
	const RECT rc = rowRect(row);
	::InvalidateRect(_list, &rc, FALSE);
}

LRESULT DocumentPaneDlg::onListCustomDraw(NMLVCUSTOMDRAW* cd)
{
	switch (cd->nmcd.dwDrawStage)
	{
		case CDDS_PREPAINT:
			return CDRF_NOTIFYITEMDRAW | CDRF_NOTIFYPOSTPAINT;
		case CDDS_ITEMPREPAINT:
		{
			const int row = static_cast<int>(cd->nmcd.dwItemSpec);
			drawRow(cd->nmcd.hdc, row, rowRect(row));
			return CDRF_SKIPDEFAULT;
		}
		case CDDS_POSTPAINT:
		{
			if (_dragDoc != kNoDoc && _insertIndex >= 0)
			{
				const int n = static_cast<int>(_c.list().displayCount());
				int y = 0;
				if (n == 0)
					y = 0;
				else if (_insertIndex < n)
					y = rowRect(_insertIndex).top;
				else
					y = rowRect(n - 1).bottom;
				RECT client{};
				::GetClientRect(_list, &client);
				const int t = std::max(2, scaleForDpi(2, _dpi));
				RECT line{ client.left, y - t / 2, client.right, y - t / 2 + t };
				HBRUSH br = ::CreateSolidBrush(_pal.edge);
				::FillRect(cd->nmcd.hdc, &line, br);
				// small end caps make the marker easier to see
				RECT capL{ client.left, y - t * 2, client.left + t, y + t * 2 };
				RECT capR{ client.right - t, y - t * 2, client.right, y + t * 2 };
				::FillRect(cd->nmcd.hdc, &capL, br);
				::FillRect(cd->nmcd.hdc, &capR, br);
				::DeleteObject(br);
			}
			return CDRF_DODEFAULT;
		}
		default:
			return CDRF_DODEFAULT;
	}
}

void DocumentPaneDlg::drawRow(HDC hdc, int row, const RECT& rc)
{
	if (isSeparatorRow(row))
	{
		drawSeparator(hdc, rc);
		return;
	}
	const DocId id = docAt(row);
	const Document* d = _c.model().find(id);
	if (!d)
		return;

	const bool selected = (ListView_GetItemState(_list, row, LVIS_SELECTED) & LVIS_SELECTED) != 0;
	COLORREF back = _pal.listBack;
	if (selected)
		back = _pal.selBack; // drawn on top of the shading, with or without focus
	else if (auto shade = _c.rowShade(id, _pal.listBack))
		back = *shade;

	// The bar of edited documents has its own strip at the start of the row, which
	// keeps the list's background, so neither the tint nor the selection hides it.
	RECT rowRc = rc;
	if (_c.settings().shadingEnabled)
	{
		const int barWidth = scaleForDpi(4, _dpi);
		rowRc.left += barWidth + scaleForDpi(3, _dpi);
		RECT strip{ rc.left, rc.top, rowRc.left, rc.bottom };
		HBRUSH stripBr = ::CreateSolidBrush(_pal.listBack);
		::FillRect(hdc, &strip, stripBr);
		::DeleteObject(stripBr);
		if (auto bar = _c.rowEditBar(id, _pal.listBack))
		{
			strip.right = strip.left + barWidth;
			HBRUSH barBr = ::CreateSolidBrush(*bar);
			::FillRect(hdc, &strip, barBr);
			::DeleteObject(barBr);
		}
	}

	HBRUSH br = ::CreateSolidBrush(back);
	::FillRect(hdc, &rowRc, br);
	::DeleteObject(br);

	const int pad = scaleForDpi(4, _dpi);
	int x = rowRc.left + pad;

	// The icon always tells the type; a lock in its corner means read-only.
	const int iconTop = rc.top + (rc.bottom - rc.top - _iconSize) / 2;
	if (HICON icon = d->untitled ? _c.icons().resourceIcon(IDI_UNTITLED, _iconSize)
	                             : _c.icons().fileTypeIcon(d->fileName, _iconSize))
		::DrawIconEx(hdc, x, iconTop, icon, _iconSize, _iconSize, 0, nullptr, DI_NORMAL);
	if (d->readOnly)
		if (HICON lock = _c.icons().resourceIcon(IDI_READONLY, _iconSize))
			::DrawIconEx(hdc, x, iconTop, lock, _iconSize, _iconSize, 0, nullptr, DI_NORMAL);
	x += _iconSize + pad;

	COLORREF text = _pal.listText;
	if (selected)
		text = _pal.selText;
	else if (d->isUnavailable())
		text = _pal.dimText;
	// Unsaved changes: an asterisk before the name (a narrow panel would cut it
	// off after the name) and the name in bold.
	x = drawModifiedColumn(hdc, x, rc, d->modified, _boldFont, text, _dpi);

	const bool showClose = _c.settings().closeButtonOnHover && row == _hotRow && _dragDoc == kNoDoc;
	RECT textRc{ x, rc.top, rc.right - pad, rc.bottom };
	if (showClose)
		textRc.right = closeButtonRect(row).left - pad;

	HGDIOBJ oldFont = ::SelectObject(hdc, d->modified && _boldFont ? _boldFont : _font);
	::SetBkMode(hdc, TRANSPARENT);
	::SetTextColor(hdc, text);
	const UINT format = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX | DT_LEFT;
	::DrawTextW(hdc, d->fileName.c_str(), static_cast<int>(d->fileName.size()), &textRc, format);
	if (!d->folderHint.empty())
	{
		// Another open document has this file name: the folder that tells them
		// apart follows, dimmed.
		SIZE nameSize{};
		::GetTextExtentPoint32W(hdc, d->fileName.c_str(), static_cast<int>(d->fileName.size()), &nameSize);
		RECT hintRc = textRc;
		hintRc.left += nameSize.cx + scaleForDpi(6, _dpi);
		if (hintRc.right - hintRc.left >= scaleForDpi(24, _dpi))
		{
			const std::wstring hint = str::FolderHintPrefix + d->folderHint;
			::SelectObject(hdc, _font);
			if (!selected)
				::SetTextColor(hdc, _pal.dimText);
			::DrawTextW(hdc, hint.c_str(), static_cast<int>(hint.size()), &hintRc, format);
		}
	}
	::SelectObject(hdc, oldFont);

	if (showClose)
		drawCloseButton(hdc, closeButtonRect(row), _hotClose, text);
}

void DocumentPaneDlg::drawSeparator(HDC hdc, const RECT& rc)
{
	// Like a menu separator: an empty row with a line across its middle, set
	// in from both sides. Never drawn as selected, hot or shaded.
	HBRUSH back = ::CreateSolidBrush(_pal.listBack);
	::FillRect(hdc, &rc, back);
	::DeleteObject(back);

	const int inset = scaleForDpi(8, _dpi);
	const int thickness = std::max(1, scaleForDpi(1, _dpi));
	RECT line{ rc.left + inset, 0, rc.right - inset, 0 };
	line.top = rc.top + (rc.bottom - rc.top - thickness) / 2;
	line.bottom = line.top + thickness;
	if (line.right <= line.left)
		return;
	HBRUSH br = ::CreateSolidBrush(_pal.dimText);
	::FillRect(hdc, &line, br);
	::DeleteObject(br);
}

void DocumentPaneDlg::stepOffSeparator(bool up)
{
	const int sep = _c.list().separatorDisplayRow();
	if (sep < 0 || ListView_GetNextItem(_list, -1, LVNI_FOCUSED) != sep)
		return;
	// The separator always has a document row on both sides.
	const int target = up ? sep - 1 : sep + 1;
	_ignoreSelChange = true;
	if (::GetKeyState(VK_SHIFT) >= 0)
		ListView_SetItemState(_list, -1, 0, LVIS_SELECTED); // Shift keeps the range
	ListView_SetItemState(_list, target, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
	ListView_EnsureVisible(_list, target, FALSE);
	_ignoreSelChange = false;
	captureSelection();
}

void DocumentPaneDlg::drawCloseButton(HDC hdc, const RECT& rc, bool hot, COLORREF glyph)
{
	if (hot)
	{
		HBRUSH br = ::CreateSolidBrush(_pal.hotBack);
		HPEN pen = ::CreatePen(PS_SOLID, 1, _pal.edge);
		HGDIOBJ oldBr = ::SelectObject(hdc, br);
		HGDIOBJ oldPen = ::SelectObject(hdc, pen);
		const int r = scaleForDpi(4, _dpi);
		::RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, r, r);
		::SelectObject(hdc, oldBr);
		::SelectObject(hdc, oldPen);
		::DeleteObject(br);
		::DeleteObject(pen);
		glyph = _pal.selText == glyph ? glyph : _pal.listText;
	}
	const int inset = (rc.right - rc.left) * 3 / 10;
	const int width = std::max(1, scaleForDpi(1, _dpi) + (_dpi >= 144 ? 1 : 0));
	HPEN pen = ::CreatePen(PS_SOLID, width, glyph);
	HGDIOBJ oldPen = ::SelectObject(hdc, pen);
	::MoveToEx(hdc, rc.left + inset, rc.top + inset, nullptr);
	::LineTo(hdc, rc.right - inset, rc.bottom - inset);
	::MoveToEx(hdc, rc.right - inset - 1, rc.top + inset, nullptr);
	::LineTo(hdc, rc.left + inset - 1, rc.bottom - inset);
	::SelectObject(hdc, oldPen);
	::DeleteObject(pen);
}

LRESULT DocumentPaneDlg::onToolbarCustomDraw(NMTBCUSTOMDRAW* cd)
{
	if (!_pal.dark)
		return CDRF_DODEFAULT;
	switch (cd->nmcd.dwDrawStage)
	{
		case CDDS_PREPAINT:
			::FillRect(cd->nmcd.hdc, &cd->nmcd.rc, _panelBrush);
			return CDRF_NOTIFYITEMDRAW;
		case CDDS_ITEMPREPAINT:
		{
			const UINT state = cd->nmcd.uItemState;
			if (state & (CDIS_HOT | CDIS_SELECTED | CDIS_CHECKED))
			{
				HBRUSH br = ::CreateSolidBrush(_pal.hotBack);
				::FillRect(cd->nmcd.hdc, &cd->nmcd.rc, br);
				::DeleteObject(br);
				if (state & CDIS_SELECTED)
				{
					HBRUSH edge = ::CreateSolidBrush(_pal.edge);
					::FrameRect(cd->nmcd.hdc, &cd->nmcd.rc, edge);
					::DeleteObject(edge);
				}
			}
			return TBCDRF_NOEDGES | TBCDRF_NOBACKGROUND | TBCDRF_NOOFFSET | CDRF_DODEFAULT;
		}
		default:
			return CDRF_DODEFAULT;
	}
}

// ---------------------------------------------------------------------------
// Dialog procedure
// ---------------------------------------------------------------------------

INT_PTR CALLBACK DocumentPaneDlg::run_dlgProc(UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message)
	{
		case WM_INITDIALOG:
			onInitDialog();
			return TRUE;

		case WM_SIZE:
			layout();
			return TRUE;

		case WM_DPICHANGED_AFTERPARENT:
			requestRefresh(kRefreshTheme);
			return TRUE;

		case WM_ERASEBKGND:
		{
			RECT rc{};
			::GetClientRect(_hSelf, &rc);
			::FillRect(reinterpret_cast<HDC>(wParam), &rc, _panelBrush);
			setDlgResult(_hSelf, TRUE);
			return TRUE;
		}

		case WM_CTLCOLORDLG:
			return reinterpret_cast<INT_PTR>(_panelBrush);

		case WM_CTLCOLOREDIT:
		{
			auto hdc = reinterpret_cast<HDC>(wParam);
			::SetTextColor(hdc, _pal.editText);
			::SetBkColor(hdc, _pal.editBack);
			return reinterpret_cast<INT_PTR>(_editBrush);
		}

		case WM_CTLCOLORSTATIC:
		case WM_CTLCOLORBTN:
		{
			auto hdc = reinterpret_cast<HDC>(wParam);
			::SetTextColor(hdc, _pal.panelText);
			::SetBkColor(hdc, _pal.panelBack);
			return reinterpret_cast<INT_PTR>(_panelBrush);
		}

		case WM_DP_REFRESH:
			processRefresh();
			return TRUE;

		case WM_DP_FITCOLUMN:
			_fitPosted = false;
			fitColumn();
			return TRUE;

		case WM_DESTROY:
			_c.api().addModelessDialog(_hSelf, false);
			if (_dropTarget)
			{
				::RevokeDragDrop(_list);
				_dropTarget->Release();
				_dropTarget = nullptr;
			}
			if (_oleInitialized)
			{
				::OleUninitialize();
				_oleInitialized = false;
			}
			break;

		case WM_NCDESTROY:
			// Notepad++ destroyed the panel: forget the handle so that the
			// StaticDialog destructor does not touch a dead window.
			_hSelf = nullptr;
			_list = _filter = _filterClear = _toolbar = nullptr;
			break;

		case WM_COMMAND:
			onCommand(LOWORD(wParam), HIWORD(wParam));
			return TRUE;

		case WM_CONTEXTMENU:
			if (reinterpret_cast<HWND>(wParam) == _list)
			{
				POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
				int row = -1;
				if (pt.x == -1 && pt.y == -1)
				{
					// keyboard (Shift+F10 / menu key): the selected row
					row = _c.list().displayRowOf(_selected);
					RECT rc = row >= 0 ? rowRect(row) : RECT{ 0, 0, 0, 0 };
					pt = { rc.left + scaleForDpi(16, _dpi), rc.bottom };
					::ClientToScreen(_list, &pt);
				}
				else
				{
					POINT client = pt;
					::ScreenToClient(_list, &client);
					row = rowAt(client);
				}
				onContextMenu(pt, row);
				return TRUE;
			}
			break;

		case WM_NOTIFY:
		{
			auto* hdr = reinterpret_cast<NMHDR*>(lParam);
			if (hdr->hwndFrom == _hParent || hdr->hwndFrom == ::GetParent(_hSelf))
			{
				// Docking manager notifications: DMN_CLOSE when the user closes the panel.
				if (LOWORD(hdr->code) == DMN_CLOSE)
					_c.onPanelHiddenByUser();
				DockingDlgInterface::run_dlgProc(message, wParam, lParam);
				// The docking manager reads DWLP_MSGRESULT: non-zero would refuse to close.
				setDlgResult(_hSelf, 0);
				return TRUE;
			}
			const INT_PTR r = onNotify(hdr);
			if (r != -1)
			{
				setDlgResult(_hSelf, static_cast<LRESULT>(r));
				return TRUE;
			}
			break;
		}

		default:
			break;
	}
	return DockingDlgInterface::run_dlgProc(message, wParam, lParam);
}

std::wstring DocumentPaneDlg::tooltipDetails(const Document& d) const
{
	std::wstring text;
	auto line = [&text](const wchar_t* label, const std::wstring& value) {
		if (!value.empty())
			text += std::wstring(L"\n") + label + value;
	};
	line(str::TipLastEdited, formatFileTime(d.lastEdit()));
	line(str::TipCreated, formatFileTime(d.created));
	if (_c.settings().shadingEnabled)
	{
		// What the row's colours say.
		auto rank = [](int r) { return r > 0 ? std::wstring(str::TipRanks[r - 1]) : std::wstring(); };
		static_assert(std::size(str::TipRanks) == ShadingHistory::kMaxEntries);
		line(str::TipViewedRank, rank(_c.history().viewRank(d.id)));
		line(str::TipEditedRank, rank(_c.history().editRank(d.id)));
	}
	if (d.deletedOnDisk && !d.untitled)
		line(L"", str::TipDeletedOnDisk);
	else if (d.changedOnDisk && !d.untitled)
		line(L"", str::TipModifiedOnDisk);
	return text;
}

INT_PTR DocumentPaneDlg::onNotify(NMHDR* hdr)
{
	if (hdr->hwndFrom == _list)
	{
		switch (hdr->code)
		{
			case NM_CUSTOMDRAW:
				return onListCustomDraw(reinterpret_cast<NMLVCUSTOMDRAW*>(hdr));

			case LVN_GETDISPINFOW:
			{
				auto* di = reinterpret_cast<NMLVDISPINFOW*>(hdr);
				if (di->item.mask & LVIF_TEXT)
				{
					const Document* d = _c.model().find(docAt(di->item.iItem));
					if (d && di->item.pszText && di->item.cchTextMax > 0)
						wcsncpy_s(di->item.pszText, static_cast<size_t>(di->item.cchTextMax), d->fileName.c_str(), _TRUNCATE);
				}
				return 0;
			}

			case LVN_ODFINDITEMW:
			{
				// Type-ahead search in the list.
				auto* fi = reinterpret_cast<NMLVFINDITEMW*>(hdr);
				if (!(fi->lvfi.flags & (LVFI_STRING | LVFI_PARTIAL)) || !fi->lvfi.psz)
					return -1;
				const std::wstring needle = fi->lvfi.psz;
				const int n = static_cast<int>(_c.list().displayCount());
				for (int k = 0; k < n; ++k)
				{
					const int row = (fi->iStart + k) % n;
					const Document* d = _c.model().find(docAt(row));
					if (d && d->fileName.size() >= needle.size() &&
					    ::CompareStringOrdinal(d->fileName.c_str(), static_cast<int>(needle.size()), needle.c_str(),
					                           static_cast<int>(needle.size()), TRUE) == CSTR_EQUAL)
						return row;
				}
				return -1;
			}

			case LVN_GETINFOTIPW:
			{
				auto* tip = reinterpret_cast<NMLVGETINFOTIPW*>(hdr);
				const Document* d = _c.model().find(docAt(tip->iItem));
				if (!d || !tip->pszText || tip->cchTextMax <= 0)
					return 0;
				std::wstring text = d->path; // untitled: their name
				const std::wstring details = tooltipDetails(*d);
				const size_t max = static_cast<size_t>(tip->cchTextMax) - 1;
				if (text.size() + details.size() > max && details.size() < max)
					text = L"…" + text.substr(text.size() + details.size() - max + 1); // keep the end of very long paths
				text += details;
				wcsncpy_s(tip->pszText, static_cast<size_t>(tip->cchTextMax), text.c_str(), _TRUNCATE);
				return 0;
			}

			case LVN_ITEMCHANGED:
			{
				auto* nm = reinterpret_cast<NMLISTVIEW*>(hdr);
				if (!_ignoreSelChange && (nm->uChanged & LVIF_STATE) &&
				    ((nm->uNewState ^ nm->uOldState) & (LVIS_SELECTED | LVIS_FOCUSED)))
					captureSelection();
				return 0;
			}

			case LVN_ODSTATECHANGED: // Shift+click / Shift+arrow ranges in an owner-data list
				captureSelection();
				return 0;

			case NM_CLICK:
			{
				auto* ia = reinterpret_cast<NMITEMACTIVATE*>(hdr);
				if (ia->uKeyFlags & (LVKF_CONTROL | LVKF_SHIFT))
					return 0; // Ctrl/Shift+click only changes the selection
				const int row = ia->iItem >= 0 ? ia->iItem : rowAt(ia->ptAction);
				if (row >= 0)
					activateRow(row);
				return 0;
			}

			case LVN_BEGINDRAG:
				beginDrag(reinterpret_cast<NMLISTVIEW*>(hdr)->iItem);
				return 0;

			default:
				return -1;
		}
	}

	if (hdr->hwndFrom == _toolbar)
	{
		switch (hdr->code)
		{
			case NM_CUSTOMDRAW:
				return onToolbarCustomDraw(reinterpret_cast<NMTBCUSTOMDRAW*>(hdr));
			case TBN_GETINFOTIPW:
			{
				auto* tip = reinterpret_cast<NMTBGETINFOTIPW*>(hdr);
				for (const auto& b : kButtons)
					if (b.id == tip->iItem && b.tip)
						wcsncpy_s(tip->pszText, static_cast<size_t>(tip->cchTextMax), b.tip, _TRUNCATE);
				return 0;
			}
			default:
				return -1;
		}
	}

	// Tooltips of the toolbar arrive as TTN_GETDISPINFO when TBN_GETINFOTIP is not used.
	if (hdr->code == TTN_GETDISPINFOW)
	{
		auto* di = reinterpret_cast<NMTTDISPINFOW*>(hdr);
		for (const auto& b : kButtons)
			if (b.id != 0 && static_cast<UINT_PTR>(b.id) == hdr->idFrom)
				di->lpszText = const_cast<wchar_t*>(b.tip);
		return 0;
	}
	return -1;
}

void DocumentPaneDlg::onCommand(int id, int code)
{
	switch (id)
	{
		case IDC_FILTER:
			if (code == EN_CHANGE)
				onFilterChanged();
			break;
		case IDC_FILTERCLEAR:
			if (code == BN_CLICKED)
			{
				::SetWindowTextW(_filter, L"");
				::SetFocus(_filter);
			}
			break;
		case IDC_TB_NEW:
			_c.toolbarCommand(IDM_FILE_NEW);
			break;
		case IDC_TB_OPEN:
			_c.toolbarCommand(IDM_FILE_OPEN);
			break;
		case IDC_TB_SAVE:
			_c.toolbarCommand(IDM_FILE_SAVE);
			break;
		case IDC_TB_SAVEAS:
			_c.toolbarCommand(IDM_FILE_SAVEAS);
			break;
		case IDC_TB_PREV:
			_c.previousDocument();
			break;
		case IDC_TB_NEXT:
			_c.nextDocument();
			break;
		case IDC_TB_SHOWACTIVE:
			_c.showActiveDocument();
			break;
		case IDOK:
		case IDCANCEL:
			// Enter/Escape routed through IsDialogMessage: ignore (handled in the subclasses).
			break;
		default:
			break;
	}
}

void DocumentPaneDlg::onFilterChanged()
{
	const int len = ::GetWindowTextLengthW(_filter);
	std::wstring text(static_cast<size_t>(len) + 1, L'\0');
	::GetWindowTextW(_filter, text.data(), len + 1);
	text.resize(static_cast<size_t>(len));
	if (text == _filterText)
		return;
	_filterText = text;
	::EnableWindow(_filterClear, !text.empty());
	_c.setFilterText(text);
	// apply at once: typing should feel instant
	_refreshPosted = false;
	_pendingFlags |= kRefreshRows | kRefreshSelection;
	processRefresh();
}

void DocumentPaneDlg::activateRow(int row)
{
	const DocId id = docAt(row);
	if (id == kNoDoc)
		return;
	_selected = id;
	_selection.clear();
	_c.activateDocument(id); // also gives the keyboard focus back to the editor
}

// ---------------------------------------------------------------------------
// Subclassed controls
// ---------------------------------------------------------------------------

LRESULT CALLBACK DocumentPaneDlg::listSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR ref)
{
	return reinterpret_cast<DocumentPaneDlg*>(ref)->listProc(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK DocumentPaneDlg::filterSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR ref)
{
	return reinterpret_cast<DocumentPaneDlg*>(ref)->filterProc(hwnd, msg, wParam, lParam);
}

LRESULT DocumentPaneDlg::listProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg)
	{
		case WM_GETDLGCODE:
			if (lParam)
			{
				const auto* m = reinterpret_cast<const MSG*>(lParam);
				if (m->message == WM_KEYDOWN &&
				    (m->wParam == VK_RETURN || m->wParam == VK_ESCAPE || m->wParam == VK_DELETE ||
				     ((m->wParam == 'A' || m->wParam == 'F') && ::GetKeyState(VK_CONTROL) < 0)))
					return DLGC_WANTALLKEYS;
			}
			break;

		case WM_KEYDOWN:
			if (wParam == VK_DELETE)
			{
				closeSelected();
				return 0;
			}
			if (wParam == 'F' && ::GetKeyState(VK_CONTROL) < 0)
			{
				focusFilter();
				return 0;
			}
			if (wParam == 'A' && ::GetKeyState(VK_CONTROL) < 0)
			{
				ListView_SetItemState(hwnd, -1, LVIS_SELECTED, LVIS_SELECTED); // captured via LVN_ITEMCHANGED
				return 0;
			}
			if (wParam == VK_RETURN)
			{
				activateRow(_c.list().displayRowOf(_selected));
				return 0;
			}
			if (wParam == VK_ESCAPE)
			{
				_selection.clear();
				selectActive(true);
				_c.api().focusEditor();
				return 0;
			}
			if (wParam == VK_UP || wParam == VK_DOWN || wParam == VK_PRIOR || wParam == VK_NEXT)
			{
				// The control moves the focus; it must not stop on the separator.
				const LRESULT r = ::DefSubclassProc(hwnd, msg, wParam, lParam);
				stepOffSeparator(wParam == VK_UP || wParam == VK_PRIOR);
				return r;
			}
			break;

		case WM_CHAR:
			if (wParam == L'\r' || wParam == 27 || wParam == 1 /* Ctrl+A */ || wParam == 6 /* Ctrl+F */)
				return 0; // no beep, no type-ahead
			if ((wParam >= 0x20 && wParam != 0x7F) || (wParam == L'\b' && ::GetWindowTextLengthW(_filter) > 0))
			{
				// Typing in the list filters it: continue in the filter field.
				::SetFocus(_filter);
				::SendMessageW(_filter, EM_SETSEL, static_cast<WPARAM>(-1), -1); // caret at the end
				::SendMessageW(_filter, WM_CHAR, wParam, lParam);
				return 0;
			}
			break;

		case WM_MOUSEMOVE:
		{
			if (!_c.settings().closeButtonOnHover)
				break;
			const POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
			const int row = rowAt(pt);
			bool hotClose = false;
			if (row >= 0)
			{
				const RECT cb = closeButtonRect(row);
				hotClose = ::PtInRect(&cb, pt) != FALSE;
			}
			if (row != _hotRow || hotClose != _hotClose)
			{
				invalidateRow(_hotRow);
				_hotRow = row;
				_hotClose = hotClose;
				invalidateRow(_hotRow);
			}
			::KillTimer(hwnd, kHoverTimerId);
			if (!_tracking)
			{
				TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
				_tracking = ::TrackMouseEvent(&tme) != FALSE;
			}
			break;
		}

		case WM_MOUSELEAVE:
			_tracking = false;
			if (_pressedCloseRow < 0 && _hotRow >= 0)
			{
				// The row tooltip can pop up under the cursor and "take" the
				// mouse while it is still over the row: keep the button and
				// check again shortly instead of hiding it.
				POINT pt{};
				RECT client{};
				::GetCursorPos(&pt);
				::ScreenToClient(hwnd, &pt);
				::GetClientRect(hwnd, &client);
				if (::PtInRect(&client, pt))
					::SetTimer(hwnd, kHoverTimerId, 100, nullptr);
				else
					clearHover();
			}
			break;

		case WM_TIMER:
			if (wParam == kHoverTimerId)
			{
				POINT pt{};
				RECT client{};
				::GetCursorPos(&pt);
				const HWND under = ::WindowFromPoint(pt);
				::ScreenToClient(hwnd, &pt);
				::GetClientRect(hwnd, &client);
				if (under == hwnd || !::PtInRect(&client, pt))
				{
					// Back over the list (WM_MOUSEMOVE takes over) or gone.
					::KillTimer(hwnd, kHoverTimerId);
					if (under != hwnd)
						clearHover();
				}
				else
				{
					const int row = rowAt(pt);
					const bool hotClose = row >= 0 && [&] { const RECT cb = closeButtonRect(row); return ::PtInRect(&cb, pt) != FALSE; }();
					if (row != _hotRow || hotClose != _hotClose)
					{
						invalidateRow(_hotRow);
						_hotRow = row;
						_hotClose = hotClose;
						invalidateRow(_hotRow);
					}
				}
				return 0;
			}
			break;

		case WM_LBUTTONDOWN:
		case WM_LBUTTONDBLCLK:
		{
			const POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
			if (isSeparatorRow(displayRowAt(pt)))
				return 0; // a click on the separator selects nothing
			const int row = rowAt(pt);
			if (_c.settings().closeButtonOnHover && row >= 0)
			{
				const RECT cb = closeButtonRect(row);
				if (::PtInRect(&cb, pt))
				{
					// The close button: do not select or activate the row.
					_pressedCloseRow = row;
					::SetCapture(hwnd);
					return 0;
				}
			}
			if (msg == WM_LBUTTONDBLCLK)
				return 0; // single click already activated the document
			break;
		}

		case WM_LBUTTONUP:
			if (_pressedCloseRow >= 0)
			{
				const int row = _pressedCloseRow;
				_pressedCloseRow = -1;
				::ReleaseCapture();
				const POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
				const RECT cb = closeButtonRect(row);
				if (::PtInRect(&cb, pt))
				{
					_hotRow = -1;
					_hotClose = false;
					_c.closeDocument(docAt(row));
				}
				return 0;
			}
			break;

		case WM_CAPTURECHANGED:
			_pressedCloseRow = -1;
			break;

		case WM_RBUTTONDOWN:
			// Not selected by a right click either; the context menu of the empty
			// area opens (WM_CONTEXTMENU still follows the button's release).
			if (isSeparatorRow(displayRowAt(POINT{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) })))
				return 0;
			break;

		case WM_MBUTTONDOWN:
			if (_c.settings().middleClickCloses)
				return 0;
			break;

		case WM_MBUTTONUP:
			if (_c.settings().middleClickCloses)
			{
				const POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
				const int row = rowAt(pt);
				if (row >= 0)
					_c.closeDocument(docAt(row));
				return 0;
			}
			break;

		case WM_SIZE:
			// The column is fitted later, not from here. The control sends
			// WM_SIZE from inside its own scroll update when the vertical scroll
			// bar appears or goes (the item count changed). Changing the column
			// width at that moment starts a second scroll update inside the
			// first, and the scroll offset is then corrected twice: the top
			// index ends up negative and the rows are no longer painted.
			if (!_fitPosted && _hSelf)
			{
				_fitPosted = true;
				::PostMessageW(_hSelf, WM_DP_FITCOLUMN, 0, 0);
			}
			break;

		case WM_NCDESTROY:
			::KillTimer(hwnd, kHoverTimerId);
			::RemoveWindowSubclass(hwnd, listSubclassProc, kSubclassId);
			break;

		default:
			break;
	}
	return ::DefSubclassProc(hwnd, msg, wParam, lParam);
}

LRESULT DocumentPaneDlg::filterProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg)
	{
		case WM_GETDLGCODE:
			if (lParam)
			{
				const auto* m = reinterpret_cast<const MSG*>(lParam);
				if (m->message == WM_KEYDOWN &&
				    (m->wParam == VK_RETURN || m->wParam == VK_ESCAPE || m->wParam == VK_DOWN ||
				     ((m->wParam == 'A' || m->wParam == 'F') && ::GetKeyState(VK_CONTROL) < 0)))
					return DLGC_WANTALLKEYS;
			}
			break;
		case WM_KEYDOWN:
			if (wParam == VK_ESCAPE)
			{
				if (::GetWindowTextLengthW(hwnd) > 0)
					::SetWindowTextW(hwnd, L"");
				else
					_c.api().focusEditor();
				return 0;
			}
			if ((wParam == 'A' || wParam == 'F') && ::GetKeyState(VK_CONTROL) < 0)
			{
				::SendMessageW(hwnd, EM_SETSEL, 0, -1);
				return 0;
			}
			if (wParam == VK_DOWN)
			{
				if (_c.list().displayCount() > 0 && _c.list().displayRowOf(_selected) < 0)
				{
					_selected = docAt(0);
					_selection.clear();
					selectRow(0, true);
				}
				::SetFocus(_list);
				return 0;
			}
			if (wParam == VK_RETURN)
			{
				int row = _c.list().displayRowOf(_selected);
				if (row < 0 && _c.list().displayCount() > 0)
					row = 0;
				activateRow(row);
				return 0;
			}
			break;
		case WM_CHAR:
			if (wParam == L'\r' || wParam == 27 || wParam == 1 || wParam == 6)
				return 0; // no beep for Enter, Escape, Ctrl+A, Ctrl+F
			break;
		case WM_NCDESTROY:
			::RemoveWindowSubclass(hwnd, filterSubclassProc, kSubclassId);
			break;
		default:
			break;
	}
	return ::DefSubclassProc(hwnd, msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// Context menu
// ---------------------------------------------------------------------------

void DocumentPaneDlg::onContextMenu(POINT screenPt, int row)
{
	const DocId doc = docAt(row);
	const Document* d = _c.model().find(doc);

	// Right-click on a row of a multiple selection: commands for the selection.
	const std::vector<DocId> selection = selectedDocuments();
	const bool multi = d && selection.size() > 1 && std::find(selection.begin(), selection.end(), doc) != selection.end();

	// Otherwise select the clicked row while the menu is open.
	if (row >= 0 && !multi)
		selectRow(row, false);

	HMENU menu = ::CreatePopupMenu();
	HMENU openWith = nullptr;
	if (multi)
	{
		wchar_t text[128];
		::swprintf_s(text, str::CtxCloseSelectedFmt, static_cast<int>(selection.size()));
		::AppendMenuW(menu, MF_STRING, ID_CTX_CLOSESELECTED, text);
		::swprintf_s(text, str::CtxSaveSelectedFmt, static_cast<int>(selection.size()));
		::AppendMenuW(menu, MF_STRING, ID_CTX_SAVESELECTED, text);
		::AppendMenuW(menu, MF_STRING, ID_CTX_COPYLOCATIONS, str::CtxCopyFullFilePaths);
		::AppendMenuW(menu, MF_STRING, ID_CTX_MOVETOOTHERVIEW, str::CtxMoveToOtherView);
		::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
	}
	else if (d && !d->untitled)
	{
		openWith = ::CreatePopupMenu();
		_openWith.load(d->path, systemMetricForDpi(SM_CXSMICON, _dpi));
		const auto& handlers = _openWith.handlers();
		UINT cmd = ID_CTX_OPENWITH_FIRST;
		for (const auto& h : handlers)
		{
			if (cmd > ID_CTX_OPENWITH_LAST)
				break;
			MENUITEMINFOW mii{};
			mii.cbSize = sizeof(mii);
			mii.fMask = MIIM_ID | MIIM_STRING | (h.bitmap ? MIIM_BITMAP : 0u);
			mii.wID = cmd++;
			mii.dwTypeData = const_cast<wchar_t*>(h.name.c_str());
			mii.hbmpItem = h.bitmap;
			::InsertMenuItemW(openWith, ::GetMenuItemCount(openWith), TRUE, &mii);
		}
		if (handlers.empty())
			::AppendMenuW(openWith, MF_STRING | MF_GRAYED, 0, str::CtxOpenWithNone);
		::AppendMenuW(openWith, MF_SEPARATOR, 0, nullptr);
		::AppendMenuW(openWith, MF_STRING, ID_CTX_OPENWITH_OTHER, str::CtxOpenWithOther);

		::AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(openWith), str::CtxOpenWith);
		::AppendMenuW(menu, MF_STRING, ID_CTX_OPEN, str::CtxOpen);
		::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
		::AppendMenuW(menu, MF_STRING, ID_CTX_COPYLOCATION, str::CtxCopyFullFilePath);
		::AppendMenuW(menu, MF_STRING, ID_CTX_RENAME, str::CtxRename);
		::AppendMenuW(menu, MF_STRING, ID_CTX_DELETE, str::CtxDelete);
		::AppendMenuW(menu, MF_STRING, ID_CTX_RELOAD, str::CtxReload);
		// Pin Document is left out: Notepad++ has a pin command (IDM_PINTAB) but no
		// API to read whether a document is pinned, so the menu could not show the
		// right label.
		::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
		::AppendMenuW(menu, MF_STRING, ID_CTX_OPENFOLDER, str::CtxOpenFolder);
		::AppendMenuW(menu, MF_STRING, ID_CTX_MOVEONETOOTHERVIEW, str::CtxMoveToOtherView);
		::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
		::AppendMenuW(menu, MF_STRING, ID_CTX_CLOSE, str::CtxClose);
		::AppendMenuW(menu, MF_STRING | (_c.model().size() > 1 ? 0u : MF_GRAYED), ID_CTX_CLOSEOTHER, str::CtxCloseOther);
		::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
		::AppendMenuW(menu, MF_STRING, ID_CTX_PRINT, str::CtxPrint);
		::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
	}
	else if (d)
	{
		::AppendMenuW(menu, MF_STRING, ID_CTX_MOVEONETOOTHERVIEW, str::CtxMoveToOtherView);
		::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
		::AppendMenuW(menu, MF_STRING, ID_CTX_CLOSE, str::CtxClose);
		::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
	}

	// For every sort order: with Tab Order the untitled documents are not together.
	bool anyUntitled = false;
	for (DocId id : _c.list().rows())
	{
		const Document* u = _c.model().find(id);
		if (u && u->untitled)
		{
			anyUntitled = true;
			break;
		}
	}
	::AppendMenuW(menu, MF_STRING | (anyUntitled ? 0u : MF_GRAYED), ID_CTX_SELECTUNTITLED, str::CtxSelectUntitled);
	// The command of the plugin menu: also for untitled documents the filter hides.
	const auto& docs = _c.model().documents();
	const bool untitledOpen = std::any_of(docs.begin(), docs.end(), [](const auto& u) { return u->untitled; });
	::AppendMenuW(menu, MF_STRING | (untitledOpen ? 0u : MF_GRAYED), ID_CTX_CLOSEUNTITLED, str::MenuCloseUntitled);
	::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

	const SortOptions& so = _c.settings().sort;
	HMENU sortMenu = ::CreatePopupMenu();
	::AppendMenuW(sortMenu, MF_STRING, ID_CTX_SORT_NAME, str::SortName);
	::AppendMenuW(sortMenu, MF_STRING, ID_CTX_SORT_PATH, str::SortPath);
	::AppendMenuW(sortMenu, MF_STRING, ID_CTX_SORT_OPENING, str::SortOpening);
	::AppendMenuW(sortMenu, MF_STRING, ID_CTX_SORT_LASTEDIT, str::SortLastEdit);
	::AppendMenuW(sortMenu, MF_STRING, ID_CTX_SORT_CUSTOM, str::SortCustom);
	::AppendMenuW(sortMenu, MF_STRING, ID_CTX_SORT_TAB, str::SortTab);
	UINT checked = ID_CTX_SORT_NAME;
	switch (so.order)
	{
		case SortOrder::DocumentName: checked = ID_CTX_SORT_NAME; break;
		case SortOrder::DocumentPath: checked = ID_CTX_SORT_PATH; break;
		case SortOrder::OpeningOrder: checked = ID_CTX_SORT_OPENING; break;
		case SortOrder::LastEdit: checked = ID_CTX_SORT_LASTEDIT; break;
		case SortOrder::CustomSorting: checked = ID_CTX_SORT_CUSTOM; break;
		case SortOrder::TabOrder: checked = ID_CTX_SORT_TAB; break;
	}
	::CheckMenuRadioItem(sortMenu, ID_CTX_SORT_NAME, ID_CTX_SORT_TAB, checked, MF_BYCOMMAND);
	::AppendMenuW(sortMenu, MF_SEPARATOR, 0, nullptr);
	::AppendMenuW(sortMenu,
	              MF_STRING | (so.untitledFirst ? MF_CHECKED : 0u) | (so.appliesUntitledFirst() ? 0u : MF_GRAYED),
	              ID_CTX_UNTITLEDFIRST, str::CtxUntitledFirst);
	::AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(sortMenu), str::CtxSortBy);
	if (_c.settings().shadingEnabled)
		::AppendMenuW(menu, MF_STRING, ID_CTX_CLEARHISTORY, str::CtxClearHistory);

	const UINT cmd = static_cast<UINT>(
	    ::TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, screenPt.x, screenPt.y, _hSelf, nullptr));
	::DestroyMenu(menu); // also destroys the submenus

	// Restore the previous selection.
	showSelection(false);

	if (cmd != 0)
		runContextCommand(static_cast<int>(cmd), doc);
	_openWith.clear();
}

void DocumentPaneDlg::runContextCommand(int cmd, DocId doc)
{
	const Document* d = _c.model().find(doc);
	const std::wstring path = d ? d->path : std::wstring();
	if (cmd >= static_cast<int>(ID_CTX_OPENWITH_FIRST) && cmd <= static_cast<int>(ID_CTX_OPENWITH_LAST))
	{
		_openWith.invoke(static_cast<size_t>(cmd - ID_CTX_OPENWITH_FIRST), path);
		return;
	}
	switch (cmd)
	{
		case ID_CTX_OPENWITH_OTHER: showOpenWithDialog(_hSelf, path); break;
		case ID_CTX_OPEN: _c.openDialogFrom(doc); break;
		case ID_CTX_COPYLOCATION: _c.copyLocation(doc); break;
		case ID_CTX_RENAME: _c.renameDocument(doc); break;
		case ID_CTX_DELETE: _c.deleteDocument(doc); break;
		case ID_CTX_RELOAD: _c.reloadDocument(doc); break;
		case ID_CTX_OPENFOLDER: _c.openContainingFolderOf(doc); break;
		case ID_CTX_CLOSE: _c.closeDocument(doc); break;
		case ID_CTX_CLOSEOTHER: _c.closeOtherDocuments(doc); break;
		case ID_CTX_CLOSESELECTED: closeSelected(); break;
		case ID_CTX_SAVESELECTED: _c.saveDocuments(selectedDocuments()); break;
		case ID_CTX_COPYLOCATIONS: _c.copyLocations(selectedDocuments()); break;
		case ID_CTX_MOVETOOTHERVIEW: _c.moveToOtherView(selectedDocuments()); break;
		case ID_CTX_MOVEONETOOTHERVIEW: _c.moveToOtherView({ doc }); break;
		case ID_CTX_SELECTUNTITLED: selectUntitled(); break;
		case ID_CTX_CLOSEUNTITLED: _c.closeUntitledDocuments(); break;
		case ID_CTX_PRINT: _c.printDocument(doc); break;
		case ID_CTX_SORT_NAME: _c.setSortOrder(SortOrder::DocumentName); break;
		case ID_CTX_SORT_PATH: _c.setSortOrder(SortOrder::DocumentPath); break;
		case ID_CTX_SORT_OPENING: _c.setSortOrder(SortOrder::OpeningOrder); break;
		case ID_CTX_SORT_LASTEDIT: _c.setSortOrder(SortOrder::LastEdit); break;
		case ID_CTX_SORT_CUSTOM: _c.setSortOrder(SortOrder::CustomSorting); break;
		case ID_CTX_SORT_TAB: _c.setSortOrder(SortOrder::TabOrder); break;
		case ID_CTX_UNTITLEDFIRST: _c.setUntitledFirst(!_c.settings().sort.untitledFirst); break;
		case ID_CTX_CLEARHISTORY: _c.clearHistory(); break;
		default: break;
	}
}

// ---------------------------------------------------------------------------
// Drag and drop
// ---------------------------------------------------------------------------

void DocumentPaneDlg::beginDrag(int row)
{
	const DocId doc = docAt(row);
	const Document* d = _c.model().find(doc);
	if (!d || !_dropTarget)
		return;
	const bool canReorder = _c.canReorderRows();
	const bool canExport = !d->untitled && !d->deletedOnDisk;
	if (!canReorder && !canExport)
		return;

	IDataObject* data = canExport ? createFileDataObject(d->path) : nullptr;
	DWORD allowed = DROPEFFECT_COPY | DROPEFFECT_LINK; // never MOVE a file out of its folder
	if (!data)
	{
		if (!canReorder)
			return;
		data = createEmptyDataObject();
		allowed = DROPEFFECT_MOVE;
		if (!data)
			return;
	}

	auto* source = new DropSource();
	// Marks the drag as internal: dropping on the list itself reorders (Custom
	// Sorting, Tab Order) or does nothing (other sort orders).
	_dragDoc = doc;
	_dropRange = _c.dropRange(doc);
	_dropTarget->activeSource = source;
	_insertIndex = -1;
	DWORD effect = DROPEFFECT_NONE;
	::DoDragDrop(data, source, allowed, &effect);
	_dropTarget->activeSource = nullptr;
	source->Release();
	data->Release();
	_dragDoc = kNoDoc;
	_insertIndex = -1;
	::InvalidateRect(_list, nullptr, FALSE);
}

bool DocumentPaneDlg::dragOver(POINT pt)
{
	if (_dragDoc == kNoDoc || !_c.canReorderRows())
	{
		if (_insertIndex != -1)
		{
			_insertIndex = -1;
			::InvalidateRect(_list, nullptr, FALSE);
		}
		return false;
	}

	// Auto-scroll near the top and bottom edges.
	RECT client{};
	::GetClientRect(_list, &client);
	const ULONGLONG now = ::GetTickCount64();
	if (now - _lastAutoScroll > 80)
	{
		if (pt.y < _rowHeight / 2)
		{
			ListView_Scroll(_list, 0, -_rowHeight);
			_lastAutoScroll = now;
		}
		else if (pt.y > client.bottom - _rowHeight / 2)
		{
			ListView_Scroll(_list, 0, _rowHeight);
			_lastAutoScroll = now;
		}
	}

	const int n = static_cast<int>(_c.list().displayCount());
	int index = n;
	const int row = rowAt(pt);
	if (row >= 0)
	{
		const RECT rc = rowRect(row);
		index = pt.y < (rc.top + rc.bottom) / 2 ? row : row + 1;
	}
	else if (n > 0 && pt.y < rowRect(ListView_GetTopIndex(_list)).top)
	{
		index = ListView_GetTopIndex(_list);
	}
	index = std::clamp(index, _dropRange.first, _dropRange.second);
	if (index != _insertIndex)
	{
		_insertIndex = index;
		::InvalidateRect(_list, nullptr, FALSE);
	}
	return true;
}

void DocumentPaneDlg::dragLeave()
{
	if (_insertIndex != -1)
	{
		_insertIndex = -1;
		::InvalidateRect(_list, nullptr, FALSE);
	}
}

void DocumentPaneDlg::dragDrop(POINT pt)
{
	if (!dragOver(pt))
		return;
	const int n = static_cast<int>(_c.list().displayCount());
	const int index = std::clamp(_insertIndex, 0, n);
	const DocId before = index < n ? docAt(index) : kNoDoc;
	const DocId moved = _dragDoc;
	if (before == moved)
		return;
	_c.moveDocumentBefore(moved, before);
}

} // namespace dp
