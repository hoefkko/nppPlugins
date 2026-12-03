// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Plugins > Document Pane > Settings... (modal, OK / Cancel / Apply).

#pragma once

#include <windows.h>

namespace dp {

class Controller;

namespace SettingsDlg {
void show(HINSTANCE hInst, Controller& controller);
}

} // namespace dp
