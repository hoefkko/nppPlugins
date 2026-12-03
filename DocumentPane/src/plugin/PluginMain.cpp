// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The exported plugin interface (see PluginInterface.h).

#include "Controller.h"
#include "Strings.h"

#include "PluginInterface.h"

using dp::Controller;

BOOL APIENTRY DllMain(HINSTANCE hModule, DWORD reason, LPVOID /*reserved*/)
{
	switch (reason)
	{
		case DLL_PROCESS_ATTACH:
			::DisableThreadLibraryCalls(hModule);
			Controller::instance().setModule(hModule);
			break;
		default:
			break;
	}
	return TRUE;
}

extern "C" __declspec(dllexport) void setInfo(NppData data)
{
	Controller::instance().setInfo(data);
}

extern "C" __declspec(dllexport) const wchar_t* getName()
{
	return dp::str::PluginName;
}

extern "C" __declspec(dllexport) FuncItem* getFuncsArray(int* count)
{
	return Controller::instance().funcItems(count);
}

extern "C" __declspec(dllexport) void beNotified(SCNotification* notification)
{
	Controller::instance().notify(notification);
}

extern "C" __declspec(dllexport) LRESULT messageProc(UINT message, WPARAM /*wParam*/, LPARAM lParam)
{
	// Requests from other plugins (e.g. Command Palette), see DocumentPaneInterop.h.
	if (message == NPPM_MSGTOPLUGIN && lParam)
	{
		const auto* ci = reinterpret_cast<const CommunicationInfo*>(lParam);
		dp::Controller::instance().onInteropMessage(ci->internalMsg, ci->info);
	}
	return TRUE;
}

extern "C" __declspec(dllexport) BOOL isUnicode()
{
	return TRUE;
}
