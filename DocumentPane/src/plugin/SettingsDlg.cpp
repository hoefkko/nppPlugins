// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "SettingsDlg.h"

#include "Controller.h"
#include "Strings.h"
#include "Theme.h"
#include "resource.h"

#include <commctrl.h>
#include <commdlg.h>

namespace dp {

namespace {

struct State
{
	Controller* c = nullptr;
	Settings s;
	COLORREF listBack = RGB(255, 255, 255);
	Palette pal;
	HBRUSH dlgBrush = nullptr;
};

// Combo order as in the specification.
const SortOrder kComboOrders[] = { SortOrder::OpeningOrder, SortOrder::DocumentName, SortOrder::DocumentPath,
	                               SortOrder::LastEdit, SortOrder::CustomSorting, SortOrder::TabOrder };

const wchar_t* sortName(SortOrder o)
{
	switch (o)
	{
		case SortOrder::DocumentName: return str::SortName;
		case SortOrder::DocumentPath: return str::SortPath;
		case SortOrder::OpeningOrder: return str::SortOpening;
		case SortOrder::CustomSorting: return str::SortCustom;
		case SortOrder::LastEdit: return str::SortLastEdit;
		case SortOrder::TabOrder: return str::SortTab;
	}
	return str::SortName;
}

void check(HWND dlg, int id, bool on)
{
	::CheckDlgButton(dlg, id, on ? BST_CHECKED : BST_UNCHECKED);
}

bool checked(HWND dlg, int id)
{
	return ::IsDlgButtonChecked(dlg, id) == BST_CHECKED;
}

SortOrder comboOrder(HWND dlg)
{
	const auto sel = static_cast<int>(::SendDlgItemMessageW(dlg, IDC_SORTBY, CB_GETCURSEL, 0, 0));
	if (sel >= 0 && sel < static_cast<int>(std::size(kComboOrders)))
		return kComboOrders[sel];
	return SortOrder::DocumentName;
}

void updateEnabling(HWND dlg)
{
	const bool shading = checked(dlg, IDC_SHADING_ENABLE);
	for (int id : { IDC_VIEWSHADE_LABEL, IDC_VIEWSHADE, IDC_EDITSHADE_LABEL, IDC_EDITSHADE, IDC_RESETCOLORS })
		::EnableWindow(::GetDlgItem(dlg, id), shading);
	// "Untitled documents first" does not apply to Custom Sorting and Tab Order.
	::EnableWindow(::GetDlgItem(dlg, IDC_UNTITLEDFIRST), SortOptions{ comboOrder(dlg), false }.appliesUntitledFirst());
}

void readControls(HWND dlg, State& st)
{
	st.s.shadingEnabled = checked(dlg, IDC_SHADING_ENABLE);
	st.s.sort.order = comboOrder(dlg);
	st.s.sort.untitledFirst = checked(dlg, IDC_UNTITLEDFIRST);
	st.s.showToolbar = checked(dlg, IDC_SHOWTOOLBAR);
	st.s.closeButtonOnHover = checked(dlg, IDC_CLOSEBUTTON);
	st.s.middleClickCloses = checked(dlg, IDC_MIDDLECLICK);
	// colours are kept in st.s directly when picked
}

bool pickColor(HWND dlg, COLORREF& color)
{
	static COLORREF custom[16] = {};
	CHOOSECOLORW cc{};
	cc.lStructSize = sizeof(cc);
	cc.hwndOwner = dlg;
	cc.rgbResult = color;
	cc.lpCustColors = custom;
	cc.Flags = CC_RGBINIT | CC_FULLOPEN;
	if (!::ChooseColorW(&cc))
		return false;
	color = cc.rgbResult;
	return true;
}

void drawColorButton(const DRAWITEMSTRUCT* di, const State& st)
{
	const bool isView = di->CtlID == IDC_VIEWSHADE;
	const COLORREF color = isView ? st.s.effectiveViewShade(st.listBack) : st.s.effectiveEditBar(st.listBack);
	const bool disabled = (di->itemState & ODS_DISABLED) != 0;
	RECT rc = di->rcItem;

	HBRUSH back = ::CreateSolidBrush(st.pal.dark ? st.pal.panelBack : ::GetSysColor(COLOR_BTNFACE));
	::FillRect(di->hDC, &rc, back);
	::DeleteObject(back);

	HPEN pen = ::CreatePen(PS_SOLID, 1, st.pal.dark ? st.pal.edge : ::GetSysColor(COLOR_BTNSHADOW));
	HGDIOBJ oldPen = ::SelectObject(di->hDC, pen);
	HGDIOBJ oldBrush = ::SelectObject(di->hDC, ::GetStockObject(NULL_BRUSH));
	::Rectangle(di->hDC, rc.left, rc.top, rc.right, rc.bottom);
	::SelectObject(di->hDC, oldBrush);
	::SelectObject(di->hDC, oldPen);
	::DeleteObject(pen);

	::InflateRect(&rc, -3, -3);
	HBRUSH swatch = ::CreateSolidBrush(disabled ? st.pal.panelBack : color);
	::FillRect(di->hDC, &rc, swatch);
	::DeleteObject(swatch);
	if (di->itemState & ODS_FOCUS)
	{
		RECT f = di->rcItem;
		::InflateRect(&f, -1, -1);
		::DrawFocusRect(di->hDC, &f);
	}
}

void initControls(HWND dlg, State& st)
{
	::SetWindowTextW(dlg, str::SettingsTitle);
	::SetDlgItemTextW(dlg, IDC_SHADING_ENABLE, str::SetShading);
	::SetDlgItemTextW(dlg, IDC_VIEWSHADE_LABEL, str::SetViewedShade);
	::SetDlgItemTextW(dlg, IDC_EDITSHADE_LABEL, str::SetModifiedShade);
	::SetDlgItemTextW(dlg, IDC_RESETCOLORS, str::SetResetColors);
	::SetDlgItemTextW(dlg, IDC_LIST_GROUP, str::SetBehaviour);
	::SetDlgItemTextW(dlg, IDC_SORTBY_LABEL, str::SetSortBy);
	::SetDlgItemTextW(dlg, IDC_UNTITLEDFIRST, str::SetUntitledFirst);
	::SetDlgItemTextW(dlg, IDC_SHOWTOOLBAR, str::SetShowToolbar);
	::SetDlgItemTextW(dlg, IDC_CLOSEBUTTON, str::SetCloseButton);
	::SetDlgItemTextW(dlg, IDC_MIDDLECLICK, str::SetMiddleClick);
	::SetDlgItemTextW(dlg, IDOK, str::ButtonOk);
	::SetDlgItemTextW(dlg, IDCANCEL, str::ButtonCancel);
	::SetDlgItemTextW(dlg, IDC_APPLY, str::ButtonApply);

	HWND combo = ::GetDlgItem(dlg, IDC_SORTBY);
	for (SortOrder o : kComboOrders)
		::SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(sortName(o)));
	for (size_t i = 0; i < std::size(kComboOrders); ++i)
		if (kComboOrders[i] == st.s.sort.order)
			::SendMessageW(combo, CB_SETCURSEL, i, 0);

	check(dlg, IDC_SHADING_ENABLE, st.s.shadingEnabled);
	check(dlg, IDC_UNTITLEDFIRST, st.s.sort.untitledFirst);
	check(dlg, IDC_SHOWTOOLBAR, st.s.showToolbar);
	check(dlg, IDC_CLOSEBUTTON, st.s.closeButtonOnHover);
	check(dlg, IDC_MIDDLECLICK, st.s.middleClickCloses);
	updateEnabling(dlg);
}

void centerOnParent(HWND dlg)
{
	HWND parent = ::GetParent(dlg);
	RECT pr{}, dr{};
	::GetWindowRect(parent, &pr);
	::GetWindowRect(dlg, &dr);
	const int x = pr.left + ((pr.right - pr.left) - (dr.right - dr.left)) / 2;
	const int y = pr.top + ((pr.bottom - pr.top) - (dr.bottom - dr.top)) / 2;
	::SetWindowPos(dlg, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

INT_PTR CALLBACK dlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
	auto* st = reinterpret_cast<State*>(::GetWindowLongPtrW(dlg, DWLP_USER));
	switch (msg)
	{
		case WM_INITDIALOG:
		{
			st = reinterpret_cast<State*>(lParam);
			::SetWindowLongPtrW(dlg, DWLP_USER, lParam);
			initControls(dlg, *st);
			st->c->api().darkModeSubclassAndTheme(NppDarkMode::dmfInit, dlg);
			centerOnParent(dlg);
			return TRUE;
		}

		case WM_DRAWITEM:
		{
			auto* di = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
			if (st && (di->CtlID == IDC_VIEWSHADE || di->CtlID == IDC_EDITSHADE))
			{
				drawColorButton(di, *st);
				return TRUE;
			}
			break;
		}

		case WM_COMMAND:
		{
			if (!st)
				break;
			const int id = LOWORD(wParam);
			const int code = HIWORD(wParam);
			switch (id)
			{
				case IDC_SHADING_ENABLE:
					updateEnabling(dlg);
					return TRUE;
				case IDC_SORTBY:
					if (code == CBN_SELCHANGE)
						updateEnabling(dlg);
					return TRUE;
				case IDC_VIEWSHADE:
				case IDC_EDITSHADE:
				{
					const bool isView = id == IDC_VIEWSHADE;
					COLORREF c = isView ? st->s.effectiveViewShade(st->listBack) : st->s.effectiveEditBar(st->listBack);
					if (pickColor(dlg, c))
					{
						(isView ? st->s.viewShade : st->s.editShade) = static_cast<Color>(c);
						::InvalidateRect(::GetDlgItem(dlg, id), nullptr, TRUE);
					}
					return TRUE;
				}
				case IDC_RESETCOLORS:
					st->s.viewShade.reset();
					st->s.editShade.reset();
					::InvalidateRect(::GetDlgItem(dlg, IDC_VIEWSHADE), nullptr, TRUE);
					::InvalidateRect(::GetDlgItem(dlg, IDC_EDITSHADE), nullptr, TRUE);
					return TRUE;
				case IDC_APPLY:
					readControls(dlg, *st);
					st->c->applySettings(st->s);
					return TRUE;
				case IDOK:
					readControls(dlg, *st);
					st->c->applySettings(st->s);
					::EndDialog(dlg, IDOK);
					return TRUE;
				case IDCANCEL:
					::EndDialog(dlg, IDCANCEL);
					return TRUE;
				default:
					break;
			}
			break;
		}
		default:
			break;
	}
	return FALSE;
}

} // namespace

void SettingsDlg::show(HINSTANCE hInst, Controller& controller)
{
	State st;
	st.c = &controller;
	st.s = controller.settings();
	st.pal = computePalette(controller.api());
	st.listBack = st.pal.listBack;
	::DialogBoxParamW(hInst, MAKEINTRESOURCEW(IDD_SETTINGS), controller.api().npp(), dlgProc, reinterpret_cast<LPARAM>(&st));
}

} // namespace dp
