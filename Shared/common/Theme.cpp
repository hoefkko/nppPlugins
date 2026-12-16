// Shared code for the Notepad++ plugins in this repository (Document Pane, Command Palette)
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "Theme.h"
#include "NppApi.h"

#include "Color.h"

#include <cstdlib>

namespace dp {

namespace {

using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
using GetSystemMetricsForDpiFn = int(WINAPI*)(int, UINT);
using SystemParametersInfoForDpiFn = BOOL(WINAPI*)(UINT, UINT, PVOID, UINT, UINT);

template <typename Fn>
Fn user32Proc(const char* name)
{
	static HMODULE user32 = ::GetModuleHandleW(L"user32.dll");
	return user32 ? reinterpret_cast<Fn>(reinterpret_cast<void*>(::GetProcAddress(user32, name))) : nullptr;
}

} // namespace

UINT dpiForWindow(HWND hwnd)
{
	static auto fn = user32Proc<GetDpiForWindowFn>("GetDpiForWindow");
	if (fn && hwnd)
	{
		const UINT dpi = fn(hwnd);
		if (dpi)
			return dpi;
	}
	HDC hdc = ::GetDC(nullptr);
	const int dpi = ::GetDeviceCaps(hdc, LOGPIXELSY);
	::ReleaseDC(nullptr, hdc);
	return dpi > 0 ? static_cast<UINT>(dpi) : 96;
}

int systemMetricForDpi(int index, UINT dpi)
{
	static auto fn = user32Proc<GetSystemMetricsForDpiFn>("GetSystemMetricsForDpi");
	if (fn)
		return fn(index, dpi);
	const UINT sysDpi = dpiForWindow(nullptr);
	return MulDiv(::GetSystemMetrics(index), static_cast<int>(dpi), static_cast<int>(sysDpi));
}

HFONT createBoldFont(HFONT font)
{
	LOGFONTW lf{};
	if (!font || !::GetObjectW(font, sizeof(lf), &lf))
		return nullptr;
	lf.lfWeight = FW_BOLD;
	return ::CreateFontIndirectW(&lf);
}

int drawModifiedColumn(HDC hdc, int x, const RECT& row, bool modified, HFONT boldFont, COLORREF color, UINT dpi)
{
	const int width = scaleForDpi(8, dpi);
	if (modified)
	{
		RECT rc{ x, row.top, x + width, row.bottom };
		HGDIOBJ old = boldFont ? ::SelectObject(hdc, boldFont) : nullptr;
		::SetBkMode(hdc, TRANSPARENT);
		::SetTextColor(hdc, color);
		::DrawTextW(hdc, L"*", 1, &rc, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_LEFT | DT_NOCLIP);
		if (old)
			::SelectObject(hdc, old);
	}
	return x + width;
}

HFONT createUiFont(UINT dpi)
{
	NONCLIENTMETRICSW ncm{};
	ncm.cbSize = sizeof(ncm);
	static auto fn = user32Proc<SystemParametersInfoForDpiFn>("SystemParametersInfoForDpi");
	bool ok = false;
	if (fn)
		ok = fn(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0, dpi) != FALSE;
	if (!ok)
	{
		ok = ::SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0) != FALSE;
		if (ok)
		{
			const UINT sysDpi = dpiForWindow(nullptr);
			ncm.lfMessageFont.lfHeight = MulDiv(ncm.lfMessageFont.lfHeight, static_cast<int>(dpi), static_cast<int>(sysDpi));
		}
	}
	if (!ok)
	{
		LOGFONTW lf{};
		lf.lfHeight = -MulDiv(9, static_cast<int>(dpi), 72);
		wcscpy_s(lf.lfFaceName, L"Segoe UI");
		return ::CreateFontIndirectW(&lf);
	}
	return ::CreateFontIndirectW(&ncm.lfMessageFont);
}

int luminance(COLORREF c)
{
	return (GetRValue(c) * 299 + GetGValue(c) * 587 + GetBValue(c) * 114) / 1000;
}

Palette computePalette(const NppApi& api)
{
	Palette p;
	p.dark = api.isDarkMode();
	NppDarkColors dc{};
	const bool haveDark = p.dark && api.darkColors(dc);

	// The list follows the editor's default style, like Notepad++'s own
	// Document List, Function List and Folder as Workspace panels.
	p.listBack = static_cast<COLORREF>(api.sci(0, SCI_STYLEGETBACK, STYLE_DEFAULT));
	p.listText = static_cast<COLORREF>(api.sci(0, SCI_STYLEGETFORE, STYLE_DEFAULT));
	if (p.listBack == p.listText)
	{
		p.listBack = haveDark ? dc.softerBackground : ::GetSysColor(COLOR_WINDOW);
		p.listText = haveDark ? dc.text : ::GetSysColor(COLOR_WINDOWTEXT);
	}
	const bool listIsDark = luminance(p.listBack) < 128;

	if (haveDark)
	{
		p.panelBack = dc.pureBackground;
		p.panelText = dc.text;
		p.editBack = dc.softerBackground;
		p.editText = dc.text;
		p.dimText = dc.disabledText;
		p.hotBack = dc.hotBackground;
		p.edge = dc.hotEdge;
	}
	else
	{
		p.panelBack = ::GetSysColor(COLOR_3DFACE);
		p.panelText = ::GetSysColor(COLOR_BTNTEXT);
		p.editBack = ::GetSysColor(COLOR_WINDOW);
		p.editText = ::GetSysColor(COLOR_WINDOWTEXT);
		p.dimText = ::GetSysColor(COLOR_GRAYTEXT);
		p.hotBack = mixColors(p.listBack, ::GetSysColor(COLOR_HIGHLIGHT), 0.25);
		p.edge = ::GetSysColor(COLOR_HIGHLIGHT);
	}

	// Keep the disabled colour readable on the editor background.
	if (std::abs(luminance(p.dimText) - luminance(p.listBack)) < 60)
		p.dimText = mixColors(p.listText, p.listBack, 0.5);

	if (listIsDark)
	{
		p.selBack = mixColors(p.listBack, ::GetSysColor(COLOR_HIGHLIGHT), 0.6);
		p.selText = RGB(0xFF, 0xFF, 0xFF);
		if (!haveDark)
		{
			p.hotBack = mixColors(p.listBack, RGB(0xFF, 0xFF, 0xFF), 0.15);
			p.edge = mixColors(p.listBack, RGB(0xFF, 0xFF, 0xFF), 0.6);
		}
	}
	else
	{
		p.selBack = ::GetSysColor(COLOR_HIGHLIGHT);
		p.selText = ::GetSysColor(COLOR_HIGHLIGHTTEXT);
	}
	return p;
}

} // namespace dp
