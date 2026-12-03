// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The functions Notepad++ calls in every plugin DLL.

#include "Palette.h"
#include "Strings.h"

#include "PluginInterface.h"

using dp::palette::Palette;

BOOL APIENTRY DllMain(HINSTANCE hModule, DWORD reason, LPVOID /*reserved*/)
{
	if (reason == DLL_PROCESS_ATTACH)
		Palette::instance().setModule(hModule);
	return TRUE;
}

extern "C" __declspec(dllexport) void setInfo(NppData data)
{
	Palette::instance().setInfo(data);
}

extern "C" __declspec(dllexport) const wchar_t* getName()
{
	return dp::palette::str::PluginName;
}

extern "C" __declspec(dllexport) FuncItem* getFuncsArray(int* count)
{
	return Palette::instance().funcItems(count);
}

extern "C" __declspec(dllexport) void beNotified(SCNotification* notification)
{
	Palette::instance().notify(notification);
}

extern "C" __declspec(dllexport) LRESULT messageProc(UINT /*message*/, WPARAM /*wParam*/, LPARAM /*lParam*/)
{
	return TRUE;
}

extern "C" __declspec(dllexport) BOOL isUnicode()
{
	return TRUE;
}
