// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "CloseUntitledDlg.h"

#include "NppApi.h"
#include "Strings.h"
#include "resource.h"

namespace dp::CloseUntitledDlg {

namespace {

struct State
{
	const NppApi* api = nullptr;
	const std::vector<std::wstring>* names = nullptr;
	const wchar_t* title = nullptr;
	const wchar_t* text = nullptr;
};

INT_PTR CALLBACK dlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg)
	{
		case WM_INITDIALOG:
		{
			auto* st = reinterpret_cast<State*>(lParam);
			::SetWindowTextW(dlg, st->title);
			::SetDlgItemTextW(dlg, IDC_CU_TEXT, st->text);
			::SetDlgItemTextW(dlg, IDC_CU_SAVE, str::ButtonSave);
			::SetDlgItemTextW(dlg, IDC_CU_DISCARD, str::ButtonDiscard);
			::SetDlgItemTextW(dlg, IDCANCEL, str::ButtonCancel);
			HWND list = ::GetDlgItem(dlg, IDC_CU_LIST);
			for (const auto& n : *st->names)
				::SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(n.c_str()));
			st->api->darkModeSubclassAndTheme(NppDarkMode::dmfInit, dlg);

			HWND parent = ::GetParent(dlg);
			RECT pr{}, dr{};
			::GetWindowRect(parent, &pr);
			::GetWindowRect(dlg, &dr);
			::SetWindowPos(dlg, nullptr, pr.left + ((pr.right - pr.left) - (dr.right - dr.left)) / 2,
			               pr.top + ((pr.bottom - pr.top) - (dr.bottom - dr.top)) / 2, 0, 0,
			               SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
			::SetFocus(::GetDlgItem(dlg, IDC_CU_SAVE));
			return FALSE;
		}
		case WM_COMMAND:
			switch (LOWORD(wParam))
			{
				case IDC_CU_SAVE:
				case IDC_CU_DISCARD:
				case IDCANCEL:
					::EndDialog(dlg, LOWORD(wParam));
					return TRUE;
				default:
					break;
			}
			break;
		default:
			break;
	}
	return FALSE;
}

} // namespace

Choice ask(HINSTANCE hInst, const NppApi& api, const std::vector<std::wstring>& names, const wchar_t* title,
           const wchar_t* text)
{
	State st{ &api, &names, title, text };
	const INT_PTR r = ::DialogBoxParamW(hInst, MAKEINTRESOURCEW(IDD_CLOSEUNTITLED), api.npp(), dlgProc,
	                                    reinterpret_cast<LPARAM>(&st));
	if (r == IDC_CU_SAVE)
		return Choice::Save;
	if (r == IDC_CU_DISCARD)
		return Choice::Discard;
	return Choice::Cancel;
}

} // namespace dp::CloseUntitledDlg
