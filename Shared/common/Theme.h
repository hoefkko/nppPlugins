// Shared code for the Notepad++ plugins in this repository (Document Pane, Command Palette)
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Colours, DPI and fonts for the panel and dialogs.

#pragma once

#include <windows.h>

namespace dp {

class NppApi;

// ---- DPI (per-monitor aware, with fallbacks for older Windows) ------------
UINT dpiForWindow(HWND hwnd);
inline int scaleForDpi(int value, UINT dpi) { return MulDiv(value, static_cast<int>(dpi), 96); }
int systemMetricForDpi(int index, UINT dpi);
// The UI message font (Segoe UI 9 pt on a default system) for a DPI.
HFONT createUiFont(UINT dpi);
// The bold version of a font. The caller deletes it.
HFONT createBoldFont(HFONT font);

// The narrow column before the name of an open document, with an asterisk when it
// has unsaved changes. Every row keeps the column free, so the names stay aligned
// and do not move when a document is modified. Returns where the name starts.
int drawModifiedColumn(HDC hdc, int x, const RECT& row, bool modified, HFONT boldFont, COLORREF color, UINT dpi);

// ---- colours ----------------------------------------------------------------
struct Palette
{
	bool dark = false;

	COLORREF panelBack = 0;    // dialog area (toolbar, filter row)
	COLORREF panelText = 0;
	COLORREF editBack = 0;     // filter field
	COLORREF editText = 0;

	COLORREF listBack = 0;     // the list (Notepad++ editor default style, like its own panels)
	COLORREF listText = 0;
	COLORREF dimText = 0;      // unavailable documents
	COLORREF selBack = 0;      // selection, also when the list has no focus
	COLORREF selText = 0;
	COLORREF hotBack = 0;      // toolbar/close button hover
	COLORREF edge = 0;         // insertion marker, close button hover frame
};

Palette computePalette(const NppApi& api);

// Relative luminance in 0..255 (for contrast decisions).
int luminance(COLORREF c);

} // namespace dp
