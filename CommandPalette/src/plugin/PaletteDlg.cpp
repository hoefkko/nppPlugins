// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "PaletteDlg.h"

#include "Strings.h"

#include "Color.h"

#include <commctrl.h>
#include <windowsx.h>

#include <algorithm>

namespace dp::palette {

namespace {

constexpr wchar_t kClassName[] = L"CommandPalette_Popup";
constexpr UINT_PTR kSubclassId = 0x43504C54; // 'CPLT'
constexpr UINT_PTR kRequeryTimer = 1;
constexpr UINT_PTR kGrepStepTimer = 2; // /g: next step of a search in a large document
constexpr long long kLargeDocument = 64ll * 1024 * 1024;
constexpr int IDC_CP_EDIT = 100;
constexpr int IDC_CP_LIST = 101;

bool registerClass(HINSTANCE hInst, WNDPROC proc)
{
	WNDCLASSEXW wc{};
	wc.cbSize = sizeof(wc);
	if (::GetClassInfoExW(hInst, kClassName, &wc))
		return true;
	wc.style = CS_DROPSHADOW;
	wc.lpfnWndProc = proc;
	wc.hInstance = hInst;
	wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
	wc.lpszClassName = kClassName;
	return ::RegisterClassExW(&wc) != 0;
}

// Searching the document (/g) runs a little after the last key press, so
// typing stays smooth in large files.
bool isSlowQuery(const std::wstring& text)
{
	const Query q = parseQuery(text);
	return q.mode == Mode::Grep;
}

const wchar_t* scopeLabel(Mode m)
{
	switch (m)
	{
		case Mode::Documents: return str::ScopeDocuments;
		case Mode::GoTo: return str::ScopeGoTo;
		case Mode::Files: return str::ScopeFiles;
		case Mode::Transform: return str::ScopeTransform;
		case Mode::Language: return str::ScopeLanguage;
		case Mode::Session: return str::ScopeSession;
		case Mode::Bookmark: return str::ScopeBookmark;
		case Mode::Grep: return str::ScopeGrep;
		case Mode::Recent: return str::ScopeRecent;
		case Mode::Help: return str::ScopeHelp;
		case Mode::Actions: break;
	}
	return L"";
}

const wchar_t* scopeCue(Mode m)
{
	switch (m)
	{
		case Mode::Documents: return str::CueDocuments;
		case Mode::GoTo: return str::CueGoTo;
		case Mode::Files: return str::CueFiles;
		case Mode::Transform: return str::CueTransform;
		case Mode::Language: return str::CueLanguage;
		case Mode::Session: return str::CueSession;
		case Mode::Bookmark: return str::CueBookmark;
		case Mode::Grep: return str::CueGrep;
		case Mode::Recent: return str::CueRecent;
		case Mode::Help: return str::CueHelp;
		case Mode::Actions: break;
	}
	return str::Cue;
}

IconKind scopeIcon(Mode m)
{
	switch (m)
	{
		case Mode::Documents: return IconKind::Documents;
		case Mode::GoTo: return IconKind::GoTo;
		case Mode::Files: return IconKind::Folder;
		case Mode::Transform: return IconKind::Transform;
		case Mode::Language: return IconKind::Language;
		case Mode::Session: return IconKind::Session;
		case Mode::Bookmark: return IconKind::Bookmark;
		case Mode::Grep: return IconKind::Search;
		case Mode::Recent: return IconKind::Recent;
		case Mode::Help: return IconKind::Help;
		case Mode::Actions: break;
	}
	return IconKind::None;
}

} // namespace

PaletteDlg::PaletteDlg(Palette& p) : _p(p) {}

PaletteDlg::~PaletteDlg()
{
	close();
	releaseGdi();
}

void PaletteDlg::releaseGdi()
{
	for (HGDIOBJ* o : { reinterpret_cast<HGDIOBJ*>(&_font), reinterpret_cast<HGDIOBJ*>(&_boldFont),
	                    reinterpret_cast<HGDIOBJ*>(&_backBrush),
	                    reinterpret_cast<HGDIOBJ*>(&_editBrush), reinterpret_cast<HGDIOBJ*>(&_listBrush) })
	{
		if (*o)
			::DeleteObject(*o);
		*o = nullptr;
	}
}

void PaletteDlg::show(const std::wstring& initialText)
{
	if (_wnd)
	{
		setText(initialText);
		::SetForegroundWindow(_wnd);
		::SetFocus(_edit);
		return;
	}
	HINSTANCE hInst = _p.hInst();
	if (!registerClass(hInst, wndProc))
		return;

	const HWND npp = _p.api().npp();
	_dpi = dpiForWindow(npp);
	_pal = computePalette(_p.api());
	releaseGdi();
	_font = createUiFont(_dpi);
	_boldFont = createBoldFont(_font);
	_backBrush = ::CreateSolidBrush(_pal.panelBack);
	_editBrush = ::CreateSolidBrush(_pal.editBack);
	_listBrush = ::CreateSolidBrush(_pal.listBack);
	_pad = scaleForDpi(6, _dpi);
	_iconSize = systemMetricForDpi(SM_CXSMICON, _dpi);

	HDC hdc = ::GetDC(npp);
	HGDIOBJ old = ::SelectObject(hdc, _font);
	TEXTMETRICW tm{};
	::GetTextMetricsW(hdc, &tm);
	::SelectObject(hdc, old);
	::ReleaseDC(npp, hdc);
	_textHeight = tm.tmHeight;
	_rowHeight = std::max<int>(_iconSize, tm.tmHeight) + scaleForDpi(8, _dpi);
	const int editBox = _textHeight + scaleForDpi(12, _dpi);

	// Centred over the Notepad++ window, fixed size so it does not jump while
	// the list gets shorter during typing.
	RECT nr{};
	::GetWindowRect(npp, &nr);
	const int nppW = nr.right - nr.left;
	const int nppH = nr.bottom - nr.top;
	const int width = std::min(scaleForDpi(720, _dpi), std::max(scaleForDpi(360, _dpi), nppW * 8 / 10));
	_visibleRows = 12;
	int height = 2 + 3 * _pad + editBox + _visibleRows * _rowHeight;
	if (height > nppH * 9 / 10)
	{
		_visibleRows = std::max(3, (nppH * 9 / 10 - 2 - 3 * _pad - editBox) / _rowHeight);
		height = 2 + 3 * _pad + editBox + _visibleRows * _rowHeight;
	}
	const int x = nr.left + (nppW - width) / 2;
	const int y = nr.top + (nppH - height) / 2;

	_closing = false;
	_wnd = ::CreateWindowExW(WS_EX_TOOLWINDOW, kClassName, str::PluginName, WS_POPUP | WS_BORDER | WS_CLIPCHILDREN, x,
	                         y, width, height, npp, nullptr, hInst, this);
	if (!_wnd)
		return;
	createControls();
	_p.api().darkModeSubclassAndTheme(NppDarkMode::dmfInit, _wnd);
	// Keys go through IsDialogMessage for the popup, so Notepad++'s
	// accelerators (Ctrl+A, ...) do not take them while it is open.
	_p.api().addModelessDialog(_wnd, true);

	setText(initialText);
	::ShowWindow(_wnd, SW_SHOW);
	::SetForegroundWindow(_wnd);
	::SetFocus(_edit);
}

void PaletteDlg::close()
{
	if (!_wnd || _closing)
		return;
	_closing = true;
	_p.endPreview(true); // nothing was chosen: put the editor back
	HWND wnd = _wnd;
	_p.api().addModelessDialog(wnd, false);
	::DestroyWindow(wnd); // WM_NCDESTROY clears the handles
	_items.clear();
	_closing = false;
}

void PaletteDlg::createControls()
{
	HINSTANCE hInst = _p.hInst();
	_edit = ::CreateWindowExW(0, WC_EDITW, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 0, 0, 0, 0, _wnd,
	                          reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CP_EDIT)), hInst, nullptr);
	::SendMessageW(_edit, WM_SETFONT, reinterpret_cast<WPARAM>(_font), FALSE);
	::SendMessageW(_edit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(str::Cue));
	::SetWindowSubclass(_edit, editProc, kSubclassId, reinterpret_cast<DWORD_PTR>(this));

	_list = ::CreateWindowExW(0, WC_LISTBOXW, L"",
	                          WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_OWNERDRAWFIXED | LBS_NODATA | LBS_NOINTEGRALHEIGHT |
	                              LBS_NOTIFY,
	                          0, 0, 0, 0, _wnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CP_LIST)), hInst, nullptr);
	::SendMessageW(_list, WM_SETFONT, reinterpret_cast<WPARAM>(_font), FALSE);
	::SendMessageW(_list, LB_SETITEMHEIGHT, 0, _rowHeight);
	::SetWindowSubclass(_list, listProc, kSubclassId, reinterpret_cast<DWORD_PTR>(this));
	layout();
}

RECT PaletteDlg::searchBoxRect() const
{
	RECT rc{};
	::GetClientRect(_wnd, &rc);
	return RECT{ _pad, _pad, rc.right - _pad, _pad + _textHeight + scaleForDpi(12, _dpi) };
}

void PaletteDlg::layout()
{
	RECT rc{};
	::GetClientRect(_wnd, &rc);
	const RECT box = searchBoxRect();
	const int boxH = box.bottom - box.top;
	const int inner = scaleForDpi(8, _dpi);
	int editLeft = box.left + inner;

	// The chip: [icon label ×] at the left of the box, the edit after it.
	_chipRect = RECT{};
	_chipCloseRect = RECT{};
	if (_hasScope)
	{
		const wchar_t* label = scopeLabel(_scope);
		HDC hdc = ::GetDC(_wnd);
		HGDIOBJ old = ::SelectObject(hdc, _font);
		SIZE sz{};
		::GetTextExtentPoint32W(hdc, label, static_cast<int>(::wcslen(label)), &sz);
		::SelectObject(hdc, old);
		::ReleaseDC(_wnd, hdc);

		const int chipH = boxH - 2 * scaleForDpi(3, _dpi);
		const int icon = std::min(_iconSize, chipH - scaleForDpi(2, _dpi));
		const int padX = scaleForDpi(6, _dpi);
		const int gap = scaleForDpi(5, _dpi);
		const int closeW = std::max(scaleForDpi(16, _dpi), chipH - scaleForDpi(4, _dpi));
		const int left = box.left + scaleForDpi(3, _dpi);
		const int top = box.top + (boxH - chipH) / 2;
		const int width = padX + icon + gap + sz.cx + gap + closeW + scaleForDpi(2, _dpi);
		_chipRect = RECT{ left, top, left + width, top + chipH };
		const int m = scaleForDpi(2, _dpi);
		_chipCloseRect = RECT{ _chipRect.right - m - closeW, top + m, _chipRect.right - m, top + chipH - m };
		editLeft = _chipRect.right + scaleForDpi(6, _dpi);
	}
	// The edit has no border of its own: WM_PAINT draws a padded box of the
	// edit colour around it.
	::MoveWindow(_edit, editLeft, box.top + (boxH - _textHeight) / 2, std::max<int>(0, box.right - inner - editLeft),
	             _textHeight, TRUE);
	const int top = box.bottom + _pad;
	::MoveWindow(_list, 0, top, rc.right, std::max<LONG>(0, rc.bottom - top), TRUE);
	::InvalidateRect(_wnd, &box, FALSE);
}

std::wstring PaletteDlg::editText() const
{
	const int len = ::GetWindowTextLengthW(_edit);
	std::wstring text(static_cast<size_t>(len) + 1, L'\0');
	::GetWindowTextW(_edit, text.data(), len + 1);
	text.resize(static_cast<size_t>(len));
	return text;
}

std::wstring PaletteDlg::fullText() const
{
	return _hasScope ? scopePrefix(_scope) + editText() : editText();
}

void PaletteDlg::setEditText(const std::wstring& text, size_t caret)
{
	_settingText = true;
	::SetWindowTextW(_edit, text.c_str());
	_settingText = false;
	caret = std::min(caret, text.size());
	::SendMessageW(_edit, EM_SETSEL, caret, static_cast<LPARAM>(caret));
}

void PaletteDlg::setText(const std::wstring& text)
{
	const ScopeMatch m = matchScopePrefix(text);
	setScope(m.found, m.mode);
	const std::wstring rest = m.found ? text.substr(m.length) : text;
	setEditText(rest, rest.size());
	requery(); // also when the text did not change
}

void PaletteDlg::setScope(bool on, Mode mode)
{
	if (_hasScope == on && (!on || _scope == mode))
		return;
	_hasScope = on;
	_scope = on ? mode : Mode::Actions;
	_closeHot = false;
	::SendMessageW(_edit, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(on ? scopeCue(mode) : str::Cue));
	layout();
}

void PaletteDlg::onEditChanged()
{
	if (_settingText)
		return;
	if (!_hasScope)
	{
		// "/d " (or ":", "/?") typed at the start: turn it into a chip and
		// keep what follows it in the field.
		const std::wstring text = editText();
		const ScopeMatch m = matchScopePrefix(text);
		if (m.found)
		{
			DWORD selStart = 0;
			::SendMessageW(_edit, EM_GETSEL, reinterpret_cast<WPARAM>(&selStart), 0);
			setScope(true, m.mode);
			setEditText(text.substr(m.length), selStart > m.length ? selStart - m.length : 0);
		}
	}
	::KillTimer(_wnd, kGrepStepTimer); // the running search is for the old text
	if (isSlowQuery(fullText()))
		::SetTimer(_wnd, kRequeryTimer, _p.currentDocumentLength() > kLargeDocument ? 300 : 150, nullptr);
	else
		requery();
}

void PaletteDlg::removeChipByBackspace()
{
	if (!_hasScope)
		return;
	const std::wstring rest = editText();
	const Mode mode = _scope;
	setScope(false, Mode::Actions);
	if (rest.empty())
	{
		// Give back "/" (the prefix list), so typing another letter picks
		// the right scope.
		const std::wstring undo = scopeUndoText(mode);
		setEditText(undo, undo.size());
	}
	else
		setEditText(rest, 0);
	requery();
}

void PaletteDlg::removeChip(bool keepText)
{
	if (!_hasScope)
		return;
	const std::wstring rest = keepText ? editText() : std::wstring();
	setScope(false, Mode::Actions);
	setEditText(rest, rest.size());
	requery();
	::SetFocus(_edit);
}

void PaletteDlg::handleEscape()
{
	// First Escape removes the chip and its text, the next one closes.
	if (_hasScope)
	{
		removeChip(false);
		return;
	}
	close();
	_p.api().focusEditor();
}

void PaletteDlg::paintSearchBox(HDC hdc)
{
	const RECT box = searchBoxRect();
	::FillRect(hdc, &box, _editBrush);
	HBRUSH frame = ::CreateSolidBrush(_pal.edge);
	::FrameRect(hdc, &box, frame);
	::DeleteObject(frame);
	if (!_hasScope)
		return;

	// Chip colours from the theme, so they follow light and dark mode.
	const COLORREF chipBack = mixColors(_pal.editBack, _pal.edge, 0.16);
	const COLORREF chipEdge = mixColors(_pal.editBack, _pal.edge, 0.55);
	const int radius = scaleForDpi(8, _dpi);
	HBRUSH back = ::CreateSolidBrush(chipBack);
	HPEN pen = ::CreatePen(PS_SOLID, 1, chipEdge);
	HGDIOBJ oldBrush = ::SelectObject(hdc, back);
	HGDIOBJ oldPen = ::SelectObject(hdc, pen);
	::RoundRect(hdc, _chipRect.left, _chipRect.top, _chipRect.right, _chipRect.bottom, radius, radius);

	const int chipH = _chipRect.bottom - _chipRect.top;
	const int icon = std::min(_iconSize, chipH - scaleForDpi(2, _dpi));
	int x = _chipRect.left + scaleForDpi(6, _dpi);
	Item iconItem;
	iconItem.icon = scopeIcon(_scope);
	if (HICON h = _p.iconFor(iconItem, icon))
		::DrawIconEx(hdc, x, _chipRect.top + (chipH - icon) / 2, h, icon, icon, 0, nullptr, DI_NORMAL);
	x += icon + scaleForDpi(5, _dpi);

	HGDIOBJ oldFont = ::SelectObject(hdc, _font);
	::SetBkMode(hdc, TRANSPARENT);
	::SetTextColor(hdc, _pal.editText);
	const wchar_t* label = scopeLabel(_scope);
	RECT tr{ x, _chipRect.top, _chipCloseRect.left, _chipRect.bottom };
	::DrawTextW(hdc, label, -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);

	// The ×, with a hover background.
	if (_closeHot)
	{
		HBRUSH hot = ::CreateSolidBrush(mixColors(chipBack, _pal.editText, 0.18));
		HPEN noPen = static_cast<HPEN>(::GetStockObject(NULL_PEN));
		::SelectObject(hdc, hot);
		::SelectObject(hdc, noPen);
		::RoundRect(hdc, _chipCloseRect.left, _chipCloseRect.top, _chipCloseRect.right + 1, _chipCloseRect.bottom + 1,
		            radius, radius);
		::SelectObject(hdc, back);
		::DeleteObject(hot);
	}
	::SetTextColor(hdc, _closeHot ? _pal.editText : _pal.dimText);
	RECT cr = _chipCloseRect;
	::DrawTextW(hdc, L"\u00D7", 1, &cr, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);

	::SelectObject(hdc, oldFont);
	::SelectObject(hdc, oldPen);
	::SelectObject(hdc, oldBrush);
	::DeleteObject(pen);
	::DeleteObject(back);
}

void PaletteDlg::requery()
{
	::KillTimer(_wnd, kRequeryTimer);
	_items = _p.query(fullText());
	::SendMessageW(_list, LB_SETCOUNT, _items.size(), 0);
	// Select the first row that can run.
	int sel = -1;
	for (size_t i = 0; i < _items.size(); ++i)
		if (!_items[i].disabled)
		{
			sel = static_cast<int>(i);
			break;
		}
	::SendMessageW(_list, LB_SETCURSEL, static_cast<WPARAM>(sel), 0);
	if (sel < 0)
		::SendMessageW(_list, LB_SETTOPINDEX, 0, 0);
	::InvalidateRect(_list, nullptr, FALSE);
	selectionChanged();
	updateGrepTimer();
}

void PaletteDlg::updateGrepTimer()
{
	// WM_TIMER comes after keyboard and paint messages, so typing goes on
	// while the search runs in steps.
	if (_p.grepPending())
		::SetTimer(_wnd, kGrepStepTimer, USER_TIMER_MINIMUM, nullptr);
	else
		::KillTimer(_wnd, kGrepStepTimer);
}

void PaletteDlg::grepStep()
{
	_p.grepStep();
	// Show what was found so far; keep the row the user is on.
	const int cur = static_cast<int>(::SendMessageW(_list, LB_GETCURSEL, 0, 0));
	const int top = static_cast<int>(::SendMessageW(_list, LB_GETTOPINDEX, 0, 0));
	const bool keep = cur >= 0 && cur < static_cast<int>(_items.size()) && !_items[static_cast<size_t>(cur)].disabled;
	_items = _p.query(fullText());
	::SendMessageW(_list, LB_SETCOUNT, _items.size(), 0);
	if (keep && cur < static_cast<int>(_items.size()))
	{
		::SendMessageW(_list, LB_SETCURSEL, static_cast<WPARAM>(cur), 0);
		::SendMessageW(_list, LB_SETTOPINDEX, static_cast<WPARAM>(top), 0);
	}
	else
	{
		int sel = -1;
		for (size_t i = 0; i < _items.size(); ++i)
			if (!_items[i].disabled)
			{
				sel = static_cast<int>(i);
				break;
			}
		::SendMessageW(_list, LB_SETCURSEL, static_cast<WPARAM>(sel), 0);
		if (sel >= 0)
			selectionChanged(); // first match: preview it
	}
	::InvalidateRect(_list, nullptr, FALSE);
	updateGrepTimer();
}

void PaletteDlg::selectionChanged()
{
	const int cur = static_cast<int>(::SendMessageW(_list, LB_GETCURSEL, 0, 0));
	if (cur >= 0 && cur < static_cast<int>(_items.size()))
		_p.preview(_items[static_cast<size_t>(cur)]);
	else
		_p.endPreview(true);
}

bool PaletteDlg::completeSelected()
{
	const int cur = static_cast<int>(::SendMessageW(_list, LB_GETCURSEL, 0, 0));
	if (cur < 0 || cur >= static_cast<int>(_items.size()))
		return false;
	const Item& item = _items[static_cast<size_t>(cur)];
	if (item.complete.empty())
		return false;
	setText(std::wstring(item.complete));
	return true;
}

void PaletteDlg::moveSelection(int delta)
{
	const int count = static_cast<int>(_items.size());
	if (count == 0)
		return;
	int cur = static_cast<int>(::SendMessageW(_list, LB_GETCURSEL, 0, 0));
	int next = cur < 0 ? (delta > 0 ? 0 : count - 1) : std::clamp(cur + delta, 0, count - 1);
	// Skip information rows in the direction of travel.
	const int step = delta >= 0 ? 1 : -1;
	while (next >= 0 && next < count && _items[static_cast<size_t>(next)].disabled)
		next += step;
	if (next < 0 || next >= count)
		return;
	::SendMessageW(_list, LB_SETCURSEL, static_cast<WPARAM>(next), 0);
	selectionChanged();
}

void PaletteDlg::runSelected()
{
	// A pending /g search has not run yet: run it first.
	if (::KillTimer(_wnd, kRequeryTimer))
		requery();
	const int cur = static_cast<int>(::SendMessageW(_list, LB_GETCURSEL, 0, 0));
	if (cur < 0 || cur >= static_cast<int>(_items.size()))
		return;
	const Item item = _items[static_cast<size_t>(cur)];
	if (item.disabled)
		return;
	if (!item.fillQuery.empty())
	{
		setText(item.fillQuery == L" " ? std::wstring() : item.fillQuery);
		return;
	}
	_p.endPreview(false); // the chosen row moves the editor itself
	close();
	_p.api().focusEditor();
	_p.execute(item);
}

void PaletteDlg::drawItem(const DRAWITEMSTRUCT& dis)
{
	if (dis.itemID == static_cast<UINT>(-1) || dis.itemID >= _items.size())
		return;
	const Item& it = _items[dis.itemID];
	HDC hdc = dis.hDC;
	RECT rc = dis.rcItem;
	const bool selected = (dis.itemState & ODS_SELECTED) != 0 && !it.disabled;
	HBRUSH br = ::CreateSolidBrush(selected ? _pal.selBack : _pal.listBack);
	::FillRect(hdc, &rc, br);
	::DeleteObject(br);

	int x = rc.left + _pad + scaleForDpi(4, _dpi);
	if (it.header)
	{
		// Caption row: "Recently used", the folder /f lists.
		HGDIOBJ old = ::SelectObject(hdc, _font);
		::SetBkMode(hdc, TRANSPARENT);
		::SetTextColor(hdc, _pal.dimText);
		RECT hr{ x, rc.top, rc.right - _pad, rc.bottom };
		::DrawTextW(hdc, it.text.c_str(), static_cast<int>(it.text.size()), &hr,
		            DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_PATH_ELLIPSIS);
		::SelectObject(hdc, old);
		return;
	}
	const int iconTop = rc.top + (rc.bottom - rc.top - _iconSize) / 2;
	if (HICON icon = _p.iconFor(it, _iconSize))
		::DrawIconEx(hdc, x, iconTop, icon, _iconSize, _iconSize, 0, nullptr, DI_NORMAL);
	if (it.readOnly)
		if (HICON lock = _p.readOnlyBadge(_iconSize))
			::DrawIconEx(hdc, x, iconTop, lock, _iconSize, _iconSize, 0, nullptr, DI_NORMAL);
	x += _iconSize + _pad + scaleForDpi(2, _dpi);

	HGDIOBJ oldFont = ::SelectObject(hdc, _font);
	::SetBkMode(hdc, TRANSPARENT);
	const COLORREF textColor = selected ? _pal.selText : ((it.dim || it.disabled) ? _pal.dimText : _pal.listText);
	// As in Document Pane, but without the bold name: here bold means "matched".
	if (it.document)
		x = drawModifiedColumn(hdc, x, rc, it.modified, _boldFont, textColor, _dpi);
	const COLORREF dimColor = selected ? _pal.selText : _pal.dimText;
	const UINT flags = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX;
	int right = rc.right - _pad - scaleForDpi(4, _dpi);

	// Right: the hint (shortcut, line number, ...) with a check mark before it.
	std::wstring hint = it.hint;
	if (it.checked)
		hint = hint.empty() ? std::wstring(str::Checked) : std::wstring(str::Checked) + L"  " + hint;
	if (!hint.empty())
	{
		RECT m{ 0, 0, 0, 0 };
		::DrawTextW(hdc, hint.c_str(), static_cast<int>(hint.size()), &m, flags | DT_CALCRECT);
		const int w = std::min<int>(m.right - m.left, (right - x) / 3);
		RECT hr{ right - w, rc.top, right, rc.bottom };
		::SetTextColor(hdc, dimColor);
		::DrawTextW(hdc, hint.c_str(), static_cast<int>(hint.size()), &hr, flags | DT_RIGHT | DT_END_ELLIPSIS);
		right -= w + 2 * _pad;
	}

	// The text, then the detail in the dim colour; matched characters in
	// bold and the accent colour (bold only on the selected row).
	const COLORREF accent = selected ? _pal.selText : (_pal.dark ? RGB(96, 176, 255) : RGB(30, 120, 215));
	RECT tr{ x, rc.top, right, rc.bottom };
	const int textRight = drawHighlighted(hdc, it.text, it.textHits, tr, textColor, accent, DT_END_ELLIPSIS);
	const int detailLeft = textRight + 2 * _pad;
	if (!it.detail.empty() && detailLeft < right - 4 * _pad)
	{
		RECT dr{ detailLeft, rc.top, right, rc.bottom };
		drawHighlighted(hdc, it.detail, it.detailHits, dr, dimColor, accent, DT_PATH_ELLIPSIS);
	}
	::SelectObject(hdc, oldFont);
}

int PaletteDlg::drawHighlighted(HDC hdc, const std::wstring& text, const std::vector<int>& hits, RECT rc,
                                COLORREF normal, COLORREF highlight, UINT ellipsis)
{
	const UINT flags = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX;
	const int avail = rc.right - rc.left;
	if (text.empty() || avail <= 0)
		return rc.left;
	::SelectObject(hdc, _font);
	if (hits.empty() || !_boldFont)
	{
		RECT measure = rc;
		::DrawTextW(hdc, text.c_str(), static_cast<int>(text.size()), &measure, flags | DT_CALCRECT);
		::SetTextColor(hdc, normal);
		::DrawTextW(hdc, text.c_str(), static_cast<int>(text.size()), &rc, flags | ellipsis);
		return std::min<int>(measure.right, rc.right);
	}

	// Runs of plain and matched characters.
	struct Run
	{
		size_t from;
		size_t len;
		bool hit;
		int width;
	};
	std::vector<Run> runs;
	size_t h = 0;
	for (size_t i = 0; i < text.size();)
	{
		while (h < hits.size() && hits[h] < static_cast<int>(i))
			++h;
		const bool hit = h < hits.size() && hits[h] == static_cast<int>(i);
		size_t j = i + 1;
		if (hit)
		{
			size_t k = h + 1;
			while (j < text.size() && k < hits.size() && hits[k] == static_cast<int>(j))
			{
				++j;
				++k;
			}
		}
		else
			while (j < text.size() && !(h < hits.size() && hits[h] == static_cast<int>(j)))
				++j;
		runs.push_back(Run{ i, j - i, hit, 0 });
		i = j;
	}
	int total = 0;
	for (auto& r : runs)
	{
		::SelectObject(hdc, r.hit ? _boldFont : _font);
		SIZE sz{};
		::GetTextExtentPoint32W(hdc, text.c_str() + r.from, static_cast<int>(r.len), &sz);
		r.width = sz.cx;
		total += sz.cx;
	}

	constexpr wchar_t kEllipsis[] = L"\u2026";
	int limit = rc.right;
	int ellipsisWidth = 0;
	if (total > avail)
	{
		::SelectObject(hdc, _font);
		SIZE sz{};
		::GetTextExtentPoint32W(hdc, kEllipsis, 1, &sz);
		ellipsisWidth = sz.cx;
		limit = rc.right - ellipsisWidth;
	}
	int x = rc.left;
	bool cut = false;
	for (const auto& r : runs)
	{
		::SelectObject(hdc, r.hit ? _boldFont : _font);
		::SetTextColor(hdc, r.hit ? highlight : normal);
		int len = static_cast<int>(r.len);
		int width = r.width;
		if (x + width > limit)
		{
			// Only the characters that still fit, then the ellipsis.
			int fit = 0;
			SIZE sz{};
			::GetTextExtentExPointW(hdc, text.c_str() + r.from, len, std::max(0, limit - x), &fit, nullptr, &sz);
			len = fit;
			if (len > 0)
				::GetTextExtentPoint32W(hdc, text.c_str() + r.from, len, &sz);
			width = len > 0 ? sz.cx : 0;
			cut = true;
		}
		if (len > 0)
		{
			RECT part{ x, rc.top, x + width, rc.bottom };
			::DrawTextW(hdc, text.c_str() + r.from, len, &part, flags | DT_NOCLIP);
		}
		x += width;
		if (cut)
			break;
	}
	if (cut || total > avail)
	{
		::SelectObject(hdc, _font);
		::SetTextColor(hdc, normal);
		RECT part{ x, rc.top, x + ellipsisWidth, rc.bottom };
		::DrawTextW(hdc, kEllipsis, 1, &part, flags | DT_NOCLIP);
		x += ellipsisWidth;
	}
	::SelectObject(hdc, _font);
	return x;
}

LRESULT CALLBACK PaletteDlg::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	auto* self = reinterpret_cast<PaletteDlg*>(::GetWindowLongPtrW(hwnd, GWLP_USERDATA));
	if (msg == WM_NCCREATE)
	{
		self = static_cast<PaletteDlg*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
		::SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
		self->_wnd = hwnd;
	}
	if (!self)
		return ::DefWindowProcW(hwnd, msg, wParam, lParam);
	return self->onMessage(msg, wParam, lParam);
}

LRESULT PaletteDlg::onMessage(UINT msg, WPARAM wParam, LPARAM lParam)
{
	HWND hwnd = _wnd;
	switch (msg)
	{
		case WM_ACTIVATE:
			if (LOWORD(wParam) == WA_INACTIVE && !_closing)
			{
				// Clicked elsewhere: keep the editor where the preview left it,
				// so a click into the text puts the caret where it was clicked.
				_p.endPreview(false);
				::PostMessageW(hwnd, WM_CLOSE, 0, 0);
			}
			break;

		case WM_CLOSE:
			close();
			return 0;

		case WM_TIMER:
			if (wParam == kRequeryTimer)
			{
				requery();
				return 0;
			}
			if (wParam == kGrepStepTimer)
			{
				grepStep();
				return 0;
			}
			break;

		case WM_ERASEBKGND:
		{
			RECT rc{};
			::GetClientRect(hwnd, &rc);
			::FillRect(reinterpret_cast<HDC>(wParam), &rc, _backBrush);
			return 1;
		}

		case WM_PAINT:
		{
			PAINTSTRUCT ps{};
			HDC hdc = ::BeginPaint(hwnd, &ps);
			paintSearchBox(hdc);
			::EndPaint(hwnd, &ps);
			return 0;
		}

		case WM_LBUTTONDOWN:
		{
			const POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
			if (_hasScope && ::PtInRect(&_chipCloseRect, pt))
				removeChip(true);
			else if (_hasScope && ::PtInRect(&_chipRect, pt))
			{
				::SetFocus(_edit);
				::SendMessageW(_edit, EM_SETSEL, 0, 0);
			}
			return 0;
		}

		case WM_MOUSEMOVE:
		{
			const POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
			const bool hot = _hasScope && ::PtInRect(&_chipCloseRect, pt);
			if (hot != _closeHot)
			{
				_closeHot = hot;
				::InvalidateRect(hwnd, &_chipRect, FALSE);
			}
			if (!_trackingMouse)
			{
				TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
				_trackingMouse = ::TrackMouseEvent(&tme) != FALSE;
			}
			return 0;
		}

		case WM_MOUSELEAVE:
			_trackingMouse = false;
			if (_closeHot)
			{
				_closeHot = false;
				::InvalidateRect(hwnd, &_chipRect, FALSE);
			}
			return 0;

		case WM_SETCURSOR:
			if (reinterpret_cast<HWND>(wParam) == hwnd && LOWORD(lParam) == HTCLIENT && _hasScope)
			{
				POINT pt{};
				::GetCursorPos(&pt);
				::ScreenToClient(hwnd, &pt);
				if (::PtInRect(&_chipCloseRect, pt))
				{
					::SetCursor(::LoadCursorW(nullptr, IDC_HAND));
					return TRUE;
				}
			}
			break;

		case WM_CTLCOLOREDIT:
			::SetTextColor(reinterpret_cast<HDC>(wParam), _pal.editText);
			::SetBkColor(reinterpret_cast<HDC>(wParam), _pal.editBack);
			return reinterpret_cast<LRESULT>(_editBrush);

		case WM_CTLCOLORLISTBOX:
			::SetTextColor(reinterpret_cast<HDC>(wParam), _pal.listText);
			::SetBkColor(reinterpret_cast<HDC>(wParam), _pal.listBack);
			return reinterpret_cast<LRESULT>(_listBrush);

		case WM_MEASUREITEM:
			reinterpret_cast<MEASUREITEMSTRUCT*>(lParam)->itemHeight = static_cast<UINT>(_rowHeight);
			return TRUE;

		case WM_DRAWITEM:
			if (wParam == IDC_CP_LIST)
			{
				drawItem(*reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
				return TRUE;
			}
			break;

		case WM_COMMAND:
			if (LOWORD(wParam) == IDC_CP_EDIT && HIWORD(wParam) == EN_CHANGE)
			{
				onEditChanged();
				return 0;
			}
			if (LOWORD(wParam) == IDOK)
			{
				runSelected();
				return 0;
			}
			if (LOWORD(wParam) == IDCANCEL)
			{
				handleEscape();
				return 0;
			}
			break;

		case WM_NCDESTROY:
			::KillTimer(hwnd, kRequeryTimer);
			::KillTimer(hwnd, kGrepStepTimer);
			::SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
			_wnd = _edit = _list = nullptr;
			_hasScope = false;
			_scope = Mode::Actions;
			_closeHot = _trackingMouse = _eatBackspace = false;
			break;

		default:
			break;
	}
	return ::DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK PaletteDlg::editProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR ref)
{
	auto* self = reinterpret_cast<PaletteDlg*>(ref);
	switch (msg)
	{
		case WM_GETDLGCODE:
			if (lParam)
			{
				const auto* m = reinterpret_cast<const MSG*>(lParam);
				if (m->message == WM_KEYDOWN &&
				    (m->wParam == VK_RETURN || m->wParam == VK_ESCAPE || m->wParam == VK_UP || m->wParam == VK_DOWN ||
				     m->wParam == VK_PRIOR || m->wParam == VK_NEXT || m->wParam == VK_TAB))
					return DLGC_WANTALLKEYS;
			}
			break;

		case WM_KEYDOWN:
			if (wParam != VK_BACK)
				self->_eatBackspace = false;
			switch (wParam)
			{
				case VK_BACK:
				{
					// Backspace right after the chip removes it.
					DWORD selStart = 0, selEnd = 0;
					::SendMessageW(hwnd, EM_GETSEL, reinterpret_cast<WPARAM>(&selStart),
					               reinterpret_cast<LPARAM>(&selEnd));
					if (self->_hasScope && selStart == 0 && selEnd == 0)
					{
						self->_eatBackspace = true; // its WM_CHAR must not delete a character too
						self->removeChipByBackspace();
						return 0;
					}
					self->_eatBackspace = false;
					break;
				}
				case VK_UP: self->moveSelection(-1); return 0;
				case VK_DOWN: self->moveSelection(1); return 0;
				case VK_TAB:
					// /f: Tab completes the selected name; elsewhere it moves.
					if (::GetKeyState(VK_SHIFT) >= 0 && self->completeSelected())
						return 0;
					self->moveSelection(::GetKeyState(VK_SHIFT) < 0 ? -1 : 1);
					return 0;
				case VK_PRIOR: self->moveSelection(-(self->_visibleRows - 1)); return 0;
				case VK_NEXT: self->moveSelection(self->_visibleRows - 1); return 0;
				case VK_RETURN: self->runSelected(); return 0;
				case VK_ESCAPE:
					self->handleEscape();
					return 0;
				case 'A':
					if (::GetKeyState(VK_CONTROL) < 0)
					{
						::SendMessageW(hwnd, EM_SETSEL, 0, -1);
						return 0;
					}
					break;
				default:
					break;
			}
			break;

		case WM_CHAR:
			if (wParam == L'\b' && self->_eatBackspace)
			{
				self->_eatBackspace = false;
				return 0;
			}
			// The chip appears after "/d" already: a space typed out of habit
			// right after it is dropped.
			if (wParam == L' ' && self->_hasScope && ::GetWindowTextLengthW(hwnd) == 0)
				return 0;
			if (wParam == L'\r' || wParam == 27 || wParam == L'\t' || wParam == 1)
				return 0; // no beep
			break;

		case WM_NCDESTROY:
			::RemoveWindowSubclass(hwnd, editProc, kSubclassId);
			break;

		default:
			break;
	}
	return ::DefSubclassProc(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK PaletteDlg::listProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR ref)
{
	auto* self = reinterpret_cast<PaletteDlg*>(ref);
	switch (msg)
	{
		case WM_LBUTTONDOWN:
		{
			// Select the row under the mouse; the keyboard focus stays in the search field.
			const LRESULT hit = ::SendMessageW(hwnd, LB_ITEMFROMPOINT, 0, lParam);
			if (HIWORD(hit) == 0 && LOWORD(hit) < self->_items.size() && !self->_items[LOWORD(hit)].disabled)
			{
				::SendMessageW(hwnd, LB_SETCURSEL, LOWORD(hit), 0);
				self->selectionChanged();
			}
			return 0;
		}

		case WM_LBUTTONUP:
		{
			const LRESULT hit = ::SendMessageW(hwnd, LB_ITEMFROMPOINT, 0, lParam);
			if (HIWORD(hit) == 0 && LOWORD(hit) < self->_items.size() && !self->_items[LOWORD(hit)].disabled)
			{
				::SendMessageW(hwnd, LB_SETCURSEL, LOWORD(hit), 0);
				self->runSelected();
			}
			return 0;
		}

		case WM_LBUTTONDBLCLK:
			return 0;

		case WM_NCDESTROY:
			::RemoveWindowSubclass(hwnd, listProc, kSubclassId);
			break;

		default:
			break;
	}
	return ::DefSubclassProc(hwnd, msg, wParam, lParam);
}

} // namespace dp::palette
