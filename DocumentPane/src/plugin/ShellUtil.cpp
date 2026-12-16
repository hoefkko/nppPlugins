// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ShellUtil.h"

#include "StringUtil.h"

#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>

#include <map>

namespace dp {

std::wstring extendedPath(const std::wstring& path)
{
	if (path.size() < MAX_PATH - 12 || path.rfind(L"\\\\?\\", 0) == 0)
		return path;
	if (path.rfind(L"\\\\", 0) == 0)
		return L"\\\\?\\UNC\\" + path.substr(2);
	return L"\\\\?\\" + path;
}

static std::uint64_t toUint64(const FILETIME& ft)
{
	return (static_cast<std::uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}

DiskState queryDiskState(const std::wstring& path)
{
	DiskState s;
	WIN32_FILE_ATTRIBUTE_DATA data{};
	if (::GetFileAttributesExW(extendedPath(path).c_str(), GetFileExInfoStandard, &data) &&
	    !(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
	{
		s.exists = true;
		s.readOnly = (data.dwFileAttributes & FILE_ATTRIBUTE_READONLY) != 0;
		s.created = toUint64(data.ftCreationTime);
		s.lastWrite = toUint64(data.ftLastWriteTime);
	}
	return s;
}

bool isNetworkPath(const std::wstring& path)
{
	if (path.rfind(L"\\\\", 0) == 0)
		return true;
	if (path.size() >= 2 && path[1] == L':')
	{
		static std::map<wchar_t, bool> cache;
		const wchar_t drive = static_cast<wchar_t>(towupper(path[0]));
		auto it = cache.find(drive);
		if (it != cache.end())
			return it->second;
		const wchar_t root[] = { drive, L':', L'\\', 0 };
		const bool remote = ::GetDriveTypeW(root) == DRIVE_REMOTE;
		cache[drive] = remote;
		return remote;
	}
	return false;
}

std::uint64_t currentFileTime()
{
	FILETIME ft{};
	::GetSystemTimeAsFileTime(&ft);
	return toUint64(ft);
}

std::wstring formatFileTime(std::uint64_t time)
{
	const FILETIME ft{ static_cast<DWORD>(time & 0xFFFFFFFFu), static_cast<DWORD>(time >> 32) };
	SYSTEMTIME utc{};
	SYSTEMTIME local{};
	if (time == 0 || !::FileTimeToSystemTime(&ft, &utc) || !::SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local))
		return {};
	wchar_t date[80]{};
	wchar_t clock[80]{};
	if (!::GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, &local, nullptr, date, 80, nullptr) ||
	    !::GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &local, nullptr, clock, 80))
		return {};
	return std::wstring(date) + L" " + clock;
}

bool copyTextToClipboard(HWND owner, const std::wstring& text)
{
	if (!::OpenClipboard(owner))
		return false;
	::EmptyClipboard();
	const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
	HGLOBAL mem = ::GlobalAlloc(GMEM_MOVEABLE, bytes);
	bool ok = false;
	if (mem)
	{
		if (void* p = ::GlobalLock(mem))
		{
			memcpy(p, text.c_str(), bytes);
			::GlobalUnlock(mem);
			ok = ::SetClipboardData(CF_UNICODETEXT, mem) != nullptr;
		}
		if (!ok)
			::GlobalFree(mem);
	}
	::CloseClipboard();
	return ok;
}

static PIDLIST_ABSOLUTE parsePath(const std::wstring& path)
{
	PIDLIST_ABSOLUTE pidl = nullptr;
	if (SUCCEEDED(::SHParseDisplayName(path.c_str(), nullptr, &pidl, 0, nullptr)))
		return pidl;
	if (SUCCEEDED(::SHParseDisplayName(extendedPath(path).c_str(), nullptr, &pidl, 0, nullptr)))
		return pidl;
	return nullptr;
}

bool openContainingFolder(const std::wstring& path)
{
	if (PIDLIST_ABSOLUTE pidl = parsePath(path))
	{
		const HRESULT hr = ::SHOpenFolderAndSelectItems(pidl, 0, nullptr, 0);
		::CoTaskMemFree(pidl);
		if (SUCCEEDED(hr))
			return true;
	}
	const std::wstring folder(folderOf(path));
	if (folder.empty())
		return false;
	if (PIDLIST_ABSOLUTE pidl = parsePath(folder))
	{
		const HRESULT hr = ::SHOpenFolderAndSelectItems(pidl, 0, nullptr, 0);
		::CoTaskMemFree(pidl);
		return SUCCEEDED(hr);
	}
	return false;
}

HBITMAP iconToBitmap(HICON icon, int size)
{
	if (!icon)
		return nullptr;
	BITMAPINFO bi{};
	bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bi.bmiHeader.biWidth = size;
	bi.bmiHeader.biHeight = -size;
	bi.bmiHeader.biPlanes = 1;
	bi.bmiHeader.biBitCount = 32;
	bi.bmiHeader.biCompression = BI_RGB;
	void* bits = nullptr;
	HDC screen = ::GetDC(nullptr);
	HBITMAP bmp = ::CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
	if (bmp)
	{
		HDC mem = ::CreateCompatibleDC(screen);
		HGDIOBJ old = ::SelectObject(mem, bmp);
		memset(bits, 0, static_cast<size_t>(size) * size * 4);
		::DrawIconEx(mem, 0, 0, icon, size, size, 0, nullptr, DI_NORMAL);
		::SelectObject(mem, old);
		::DeleteDC(mem);
	}
	::ReleaseDC(nullptr, screen);
	return bmp;
}

static IDataObject* dataObjectForItem(const std::wstring& path)
{
	IShellItem* item = nullptr;
	if (FAILED(::SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&item))))
	{
		if (FAILED(::SHCreateItemFromParsingName(extendedPath(path).c_str(), nullptr, IID_PPV_ARGS(&item))))
			return nullptr;
	}
	IDataObject* data = nullptr;
	item->BindToHandler(nullptr, BHID_DataObject, IID_PPV_ARGS(&data));
	item->Release();
	return data;
}

void OpenWithList::clear()
{
	for (auto& h : _handlers)
	{
		if (h.handler)
			h.handler->Release();
		if (h.bitmap)
			::DeleteObject(h.bitmap);
	}
	_handlers.clear();
}

void OpenWithList::load(const std::wstring& path, int iconSize)
{
	clear();
	const std::wstring name(fileNameOf(path));
	const size_t dot = name.find_last_of(L'.');
	const std::wstring ext = dot == std::wstring::npos ? std::wstring(L".") : name.substr(dot);

	IEnumAssocHandlers* en = nullptr;
	if (FAILED(::SHAssocEnumHandlers(ext.c_str(), ASSOC_FILTER_RECOMMENDED, &en)) || !en)
		return;
	IAssocHandler* handler = nullptr;
	ULONG fetched = 0;
	while (en->Next(1, &handler, &fetched) == S_OK && fetched == 1)
	{
		OpenWithHandler h;
		h.handler = handler;
		LPWSTR uiName = nullptr;
		if (SUCCEEDED(handler->GetUIName(&uiName)) && uiName)
		{
			h.name = uiName;
			::CoTaskMemFree(uiName);
		}
		LPWSTR iconPath = nullptr;
		int iconIndex = 0;
		if (SUCCEEDED(handler->GetIconLocation(&iconPath, &iconIndex)) && iconPath)
		{
			HICON icon = nullptr;
			const UINT sz = static_cast<UINT>(iconSize);
			if (::SHDefExtractIconW(iconPath, iconIndex, 0, &icon, nullptr, MAKELONG(sz, sz)) == S_OK && icon)
			{
				h.bitmap = iconToBitmap(icon, iconSize);
				::DestroyIcon(icon);
			}
			::CoTaskMemFree(iconPath);
		}
		if (h.name.empty())
		{
			handler->Release();
			continue;
		}
		_handlers.push_back(h);
	}
	en->Release();
}

bool OpenWithList::invoke(size_t index, const std::wstring& path) const
{
	if (index >= _handlers.size())
		return false;
	IDataObject* data = dataObjectForItem(path);
	if (!data)
		return false;
	const HRESULT hr = _handlers[index].handler->Invoke(data);
	data->Release();
	return SUCCEEDED(hr);
}

bool showOpenWithDialog(HWND owner, const std::wstring& path)
{
	OPENASINFO info{};
	info.pcszFile = path.c_str();
	info.oaifInFlags = OAIF_ALLOW_REGISTRATION | OAIF_EXEC;
	return SUCCEEDED(::SHOpenWithDialog(owner, &info));
}

IDataObject* createFileDataObject(const std::wstring& path)
{
	return dataObjectForItem(path);
}

IDataObject* createEmptyDataObject()
{
	IDataObject* data = nullptr;
	if (FAILED(::SHCreateDataObject(nullptr, 0, nullptr, nullptr, IID_PPV_ARGS(&data))))
		return nullptr;
	return data;
}

} // namespace dp
