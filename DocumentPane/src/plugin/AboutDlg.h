// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <windows.h>

namespace dp {

class NppApi;

namespace AboutDlg {
void show(HINSTANCE hInst, const NppApi& api);
}

} // namespace dp
