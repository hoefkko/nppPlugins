// Log Lexer plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The functions Notepad++ calls in every plugin DLL, and the Lexilla functions
// that make it a lexer plugin (exported undecorated through LogLexer.def).

#include "core/LogLexer.h"
#include "resource.h"

#include "core/LogLevels.h"

#include "PluginInterface.h"

#include <shlobj.h>

#include <cstring>
#include <initializer_list>
#include <iterator>
#include <string>

using dp::loglexer::LogLexer;

namespace {

constexpr const wchar_t* kPluginName = L"Log Lexer";

HINSTANCE g_module = nullptr;
NppData g_npp{};
FuncItem g_funcItems[1]{};

// The colour set that fits the current editor background (Settings > Style
// Configurator > Global Styles > Default Style).
bool editorIsDark()
{
	if (!g_npp._nppHandle)
		return false;
	const auto background = static_cast<dp::Color>(::SendMessageW(g_npp._nppHandle, NPPM_GETEDITORDEFAULTBACKGROUNDCOLOR, 0, 0));
	return dp::loglexer::isDarkBackground(background);
}

// Tells the lexers of the documents shown in both views which colour set to
// use. A lexer whose setting changes has its document restyled; other
// lexers ignore the property. Documents in the background get a new lexer
// when they are shown again.
void updateColourSet()
{
	const char* value = editorIsDark() ? "1" : "0";
	for (HWND sci : {g_npp._scintillaMainHandle, g_npp._scintillaSecondHandle})
	{
		if (sci)
			::SendMessageW(sci, SCI_SETPROPERTY, reinterpret_cast<WPARAM>(dp::loglexer::kDarkProperty), reinterpret_cast<LPARAM>(value));
	}
}

// ---- plugins\Config\LogLexer.xml ------------------------------------------------
// Right after setInfo, Notepad++ looks for the file in the plugins\Config folder of
// its own folder and then of %AppData%\Notepad++, and refuses the plugin if it is in
// neither. So when it is missing, the plugin writes its built-in copy there first.

constexpr const wchar_t* kConfigFileName = L"LogLexer.xml";

bool fileExists(const std::wstring& path)
{
	const DWORD attributes = ::GetFileAttributesW(path.c_str());
	return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

// The folder of notepad++.exe.
std::wstring nppFolder()
{
	std::wstring path(MAX_PATH, L'\0');
	for (;;)
	{
		const DWORD length = ::GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
		if (length == 0)
			return {};
		if (length < path.size())
		{
			path.resize(length);
			break;
		}
		path.resize(path.size() * 2);
	}
	const std::size_t slash = path.find_last_of(L"\\/");
	return slash == std::wstring::npos ? std::wstring{} : path.substr(0, slash);
}

// %AppData%\Notepad++, as Notepad++ computes it.
std::wstring appDataNppFolder()
{
	wchar_t roaming[MAX_PATH]{};
	if (FAILED(::SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, roaming)))
		return {};
	return std::wstring(roaming) + L"\\Notepad++";
}

// Writes the built-in LogLexer.xml to <base>\plugins\Config\, creating the folders.
bool writeConfigFile(const std::wstring& base)
{
	if (base.empty())
		return false;
	HRSRC resource = ::FindResourceW(g_module, MAKEINTRESOURCEW(IDR_LL_CONFIG_XML), RT_RCDATA);
	HGLOBAL loaded = resource ? ::LoadResource(g_module, resource) : nullptr;
	const void* data = loaded ? ::LockResource(loaded) : nullptr;
	const DWORD size = resource ? ::SizeofResource(g_module, resource) : 0;
	if (!data || size == 0)
		return false;

	std::wstring folder = base;
	::CreateDirectoryW(folder.c_str(), nullptr);
	folder += L"\\plugins";
	::CreateDirectoryW(folder.c_str(), nullptr);
	folder += L"\\Config";
	::CreateDirectoryW(folder.c_str(), nullptr);

	const std::wstring path = folder + L"\\" + kConfigFileName;
	HANDLE file = ::CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return false;
	DWORD written = 0;
	const bool ok = ::WriteFile(file, data, size, &written, nullptr) && written == size;
	::CloseHandle(file);
	if (!ok)
		::DeleteFileW(path.c_str());
	return ok;
}

void ensureConfigFile()
{
	const std::wstring npp = nppFolder();
	const std::wstring appData = appDataNppFolder();
	const std::wstring tail = std::wstring(L"\\plugins\\Config\\") + kConfigFileName;
	if ((!npp.empty() && fileExists(npp + tail)) || (!appData.empty() && fileExists(appData + tail)))
		return;
	// A portable Notepad++ (doLocalConf.xml) keeps its settings in its own folder;
	// an installed one in %AppData% (Program Files is not writable anyway).
	if (!npp.empty() && fileExists(npp + L"\\doLocalConf.xml") && writeConfigFile(npp))
		return;
	writeConfigFile(appData);
}

void about()
{
	::MessageBoxW(g_npp._nppHandle,
		L"Log Lexer " LL_VERSION_WSTRING L"\n\n"
		L"Highlights log files (Language › Log; .log and .nlog files): "
		L"the first level word on a line (info, debug, warn, error, fatal and their variants) "
		L"colours the rest of the line.\n\n"
		L"Colours: Settings › Style Configurator › Log. The light or the dark set is used "
		L"depending on the editor background.\n\n"
		L"Copyright (C) 2026 Document Pane contributors\n"
		L"License: GPL-3.0-or-later",
		kPluginName, MB_OK | MB_ICONINFORMATION);
}

} // namespace

BOOL APIENTRY DllMain(HINSTANCE hModule, DWORD reason, LPVOID /*reserved*/)
{
	if (reason == DLL_PROCESS_ATTACH)
		g_module = hModule;
	return TRUE;
}

extern "C" __declspec(dllexport) void setInfo(NppData data)
{
	g_npp = data;
	ensureConfigFile();
}

extern "C" __declspec(dllexport) const wchar_t* getName()
{
	return kPluginName;
}

extern "C" __declspec(dllexport) FuncItem* getFuncsArray(int* count)
{
	// Notepad++ refuses a plugin without at least one menu command.
	wcscpy_s(g_funcItems[0]._itemName, L"About Log Lexer");
	g_funcItems[0]._pFunc = about;
	*count = static_cast<int>(std::size(g_funcItems));
	return g_funcItems;
}

extern "C" __declspec(dllexport) void beNotified(SCNotification* notification)
{
	if (!notification || notification->nmhdr.hwndFrom != g_npp._nppHandle)
		return;
	switch (notification->nmhdr.code)
	{
	case NPPN_READY:
	case NPPN_WORDSTYLESUPDATED: // style or theme change (the default background is updated just before)
	case NPPN_DARKMODECHANGED:
		updateColourSet();
		break;
	default:
		break;
	}
}

extern "C" __declspec(dllexport) LRESULT messageProc(UINT /*message*/, WPARAM /*wParam*/, LPARAM /*lParam*/)
{
	return TRUE;
}

extern "C" __declspec(dllexport) BOOL isUnicode()
{
	return TRUE;
}

// ---- Lexilla interface ---------------------------------------------------------
// Notepad++ looks for GetLexerCount, GetLexerName and CreateLexer, then reads
// plugins\Config\LogLexer.xml for the language's extensions and styles.

using LexerFactoryFunction = Scintilla::ILexer5* (*)();

namespace {

Scintilla::ILexer5* createLogLexer()
{
	return new LogLexer(editorIsDark());
}

} // namespace

extern "C" int __stdcall GetLexerCount()
{
	return 1;
}

extern "C" void __stdcall GetLexerName(unsigned int index, char* name, int buflength)
{
	if (!name || buflength <= 0)
		return;
	name[0] = '\0';
	if (index == 0)
		strncpy_s(name, static_cast<size_t>(buflength), dp::loglexer::kLexerName, _TRUNCATE);
}

extern "C" LexerFactoryFunction __stdcall GetLexerFactory(unsigned int index)
{
	return index == 0 ? createLogLexer : nullptr;
}

extern "C" Scintilla::ILexer5* __stdcall CreateLexer(const char* name)
{
	if (!name || std::strcmp(name, dp::loglexer::kLexerName) != 0)
		return nullptr;
	return createLogLexer();
}
