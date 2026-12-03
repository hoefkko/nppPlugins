// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "AboutDlg.h"

#include "NppApi.h"
#include "Strings.h"
#include "Theme.h"
#include "resource.h"

#include <commctrl.h>
#include <shellapi.h>

#include <string>

namespace dp::AboutDlg {

namespace {

struct State
{
	const NppApi* api = nullptr;
	HINSTANCE hInst = nullptr;
	HICON icon = nullptr;
	HFONT titleFont = nullptr;
};

INT_PTR CALLBACK dlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
	auto* st = reinterpret_cast<State*>(::GetWindowLongPtrW(dlg, DWLP_USER));
	switch (msg)
	{
		case WM_INITDIALOG:
		{
			st = reinterpret_cast<State*>(lParam);
			::SetWindowLongPtrW(dlg, DWLP_USER, lParam);
			::SetWindowTextW(dlg, str::AboutTitle);
			const std::wstring title = std::wstring(str::PluginName) + L" " + str::Version;
			::SetDlgItemTextW(dlg, IDC_ABOUT_TITLE, title.c_str());
			::SetDlgItemTextW(dlg, IDC_ABOUT_TEXT, str::AboutText);
			const std::wstring link = std::wstring(str::AboutSourceLabel) + L" <a href=\"" + str::SourceUrl + L"\">" +
			                          str::SourceUrl + L"</a>";
			::SetDlgItemTextW(dlg, IDC_ABOUT_LINK, link.c_str());
			::SetDlgItemTextW(dlg, IDOK, str::ButtonOk);

			const UINT dpi = dpiForWindow(dlg);
			const int size = scaleForDpi(32, dpi);
			const bool dark = st->api->isDarkMode();
			::LoadIconWithScaleDown(st->hInst, MAKEINTRESOURCEW(dark ? IDI_PANE_D : IDI_PANE_L), size, size, &st->icon);
			::SendDlgItemMessageW(dlg, IDC_ABOUT_ICON, STM_SETICON, reinterpret_cast<WPARAM>(st->icon), 0);

			LOGFONTW lf{};
			if (HFONT f = reinterpret_cast<HFONT>(::SendMessageW(dlg, WM_GETFONT, 0, 0)))
				::GetObjectW(f, sizeof(lf), &lf);
			lf.lfWeight = FW_BOLD;
			lf.lfHeight = lf.lfHeight * 5 / 4;
			st->titleFont = ::CreateFontIndirectW(&lf);
			::SendDlgItemMessageW(dlg, IDC_ABOUT_TITLE, WM_SETFONT, reinterpret_cast<WPARAM>(st->titleFont), TRUE);

			st->api->darkModeSubclassAndTheme(NppDarkMode::dmfInit, dlg);

			HWND parent = ::GetParent(dlg);
			RECT pr{}, dr{};
			::GetWindowRect(parent, &pr);
			::GetWindowRect(dlg, &dr);
			::SetWindowPos(dlg, nullptr, pr.left + ((pr.right - pr.left) - (dr.right - dr.left)) / 2,
			               pr.top + ((pr.bottom - pr.top) - (dr.bottom - dr.top)) / 2, 0, 0,
			               SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
			return TRUE;
		}
		case WM_NOTIFY:
		{
			auto* hdr = reinterpret_cast<NMHDR*>(lParam);
			if (hdr->idFrom == IDC_ABOUT_LINK && (hdr->code == NM_CLICK || hdr->code == NM_RETURN))
			{
				auto* link = reinterpret_cast<NMLINK*>(lParam);
				::ShellExecuteW(dlg, L"open", link->item.szUrl, nullptr, nullptr, SW_SHOWNORMAL);
				return TRUE;
			}
			break;
		}
		case WM_COMMAND:
			if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
			{
				::EndDialog(dlg, IDOK);
				return TRUE;
			}
			break;
		case WM_DESTROY:
			if (st)
			{
				if (st->icon)
					::DestroyIcon(st->icon);
				if (st->titleFont)
					::DeleteObject(st->titleFont);
				st->icon = nullptr;
				st->titleFont = nullptr;
			}
			break;
		default:
			break;
	}
	return FALSE;
}

} // namespace

void show(HINSTANCE hInst, const NppApi& api)
{
	State st{ &api, hInst };
	::DialogBoxParamW(hInst, MAKEINTRESOURCEW(IDD_ABOUT), api.npp(), dlgProc, reinterpret_cast<LPARAM>(&st));
}

} // namespace dp::AboutDlg
