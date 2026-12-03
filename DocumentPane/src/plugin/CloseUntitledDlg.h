// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The one combined question asked before closing several documents with
// unsaved changes ("Close Untitled Documents", "Close Selected Documents"):
// Save... / Discard / Cancel.

#pragma once

#include <windows.h>

#include <string>
#include <vector>

namespace dp {

class NppApi;

namespace CloseUntitledDlg {

enum class Choice
{
	Save,
	Discard,
	Cancel,
};

Choice ask(HINSTANCE hInst, const NppApi& api, const std::vector<std::wstring>& names, const wchar_t* title,
           const wchar_t* text);

} // namespace CloseUntitledDlg

} // namespace dp
