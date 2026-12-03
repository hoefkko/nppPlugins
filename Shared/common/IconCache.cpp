// Shared code for the Notepad++ plugins in this repository (Document Pane, Command Palette)
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "IconCache.h"

#include "StringUtil.h"

#include <commctrl.h>
#include <commoncontrols.h>
#include <shellapi.h>
#include <shlobj.h>

namespace dp {

IconCache::~IconCache()
{
	clear();
}

void IconCache::clear()
{
	for (auto& [k, h] : _fileIcons)
		if (h)
			::DestroyIcon(h);
	for (auto& [k, h] : _resIcons)
		if (h)
			::DestroyIcon(h);
	_fileIcons.clear();
	_resIcons.clear();
}

static HICON extractFromLocation(const std::wstring& probe, int size)
{
	// The icon file and index the shell would use, extracted at the exact size
	// (better quality than stretching an image list entry).
	SHFILEINFOW sfi{};
	if (!::SHGetFileInfoW(probe.c_str(), FILE_ATTRIBUTE_NORMAL, &sfi, sizeof(sfi), SHGFI_ICONLOCATION | SHGFI_USEFILEATTRIBUTES))
		return nullptr;
	if (sfi.szDisplayName[0] == L'\0')
		return nullptr;
	HICON icon = nullptr;
	const UINT sz = static_cast<UINT>(size);
	if (::SHDefExtractIconW(sfi.szDisplayName, sfi.iIcon, 0, &icon, nullptr, MAKELONG(sz, sz)) != S_OK)
		return nullptr;
	return icon;
}

static HICON extractFromSystemImageList(const std::wstring& probe, int size)
{
	SHFILEINFOW sfi{};
	if (!::SHGetFileInfoW(probe.c_str(), FILE_ATTRIBUTE_NORMAL, &sfi, sizeof(sfi), SHGFI_SYSICONINDEX | SHGFI_USEFILEATTRIBUTES))
		return nullptr;
	// Pick the smallest system image list that is at least as large as needed.
	const int lists[] = { SHIL_SMALL, SHIL_LARGE, SHIL_EXTRALARGE };
	IImageList* best = nullptr;
	for (int which : lists)
	{
		IImageList* il = nullptr;
		if (FAILED(::SHGetImageList(which, IID_PPV_ARGS(&il))) || !il)
			continue;
		int cx = 0, cy = 0;
		il->GetIconSize(&cx, &cy);
		if (best)
			best->Release();
		best = il;
		if (cx >= size)
			break;
	}
	if (!best)
		return nullptr;
	HICON icon = nullptr;
	best->GetIcon(sfi.iIcon, ILD_TRANSPARENT, &icon);
	best->Release();
	if (!icon)
		return nullptr;
	HICON scaled = static_cast<HICON>(::CopyImage(icon, IMAGE_ICON, size, size, LR_COPYDELETEORG));
	return scaled ? scaled : icon;
}

HICON IconCache::fileTypeIcon(const std::wstring& fileName, int size)
{
	std::wstring ext;
	const size_t dot = fileName.find_last_of(L'.');
	if (dot != std::wstring::npos && dot + 1 < fileName.size())
		ext = foldCase(fileName.substr(dot));
	const auto key = std::make_pair(ext, size);
	auto it = _fileIcons.find(key);
	if (it != _fileIcons.end())
		return it->second;

	const std::wstring probe = L"file" + ext;
	HICON icon = extractFromLocation(probe, size);
	if (!icon)
		icon = extractFromSystemImageList(probe, size);
	_fileIcons[key] = icon;
	return icon;
}

HICON IconCache::resourceIcon(int id, int size)
{
	const auto key = std::make_pair(id, size);
	auto it = _resIcons.find(key);
	if (it != _resIcons.end())
		return it->second;
	HICON icon = nullptr;
	if (FAILED(::LoadIconWithScaleDown(_hInst, MAKEINTRESOURCEW(id), size, size, &icon)))
		icon = static_cast<HICON>(::LoadImageW(_hInst, MAKEINTRESOURCEW(id), IMAGE_ICON, size, size, 0));
	_resIcons[key] = icon;
	return icon;
}

} // namespace dp
