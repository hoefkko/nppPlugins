// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "PathQuery.h"

namespace dp::palette {

PathQuery splitPathQuery(std::wstring_view text)
{
	PathQuery q;
	const size_t sep = text.find_last_of(L"\\/");
	if (sep == std::wstring_view::npos)
	{
		// "C:" alone means the drive's root, like "C:\"
		if (text.size() == 2 && text[1] == L':')
		{
			q.dir = std::wstring(text) + L"\\";
			return q;
		}
		q.name = std::wstring(text);
		return q;
	}
	q.dir = std::wstring(text.substr(0, sep + 1));
	q.name = std::wstring(text.substr(sep + 1));
	return q;
}

bool isAbsolutePath(std::wstring_view path)
{
	if (path.size() >= 3 && path[1] == L':' && (path[2] == L'\\' || path[2] == L'/'))
		return true;
	return !path.empty() && (path[0] == L'\\' || path[0] == L'/');
}

std::wstring completePath(const PathQuery& q, std::wstring_view entryName, bool isFolder)
{
	std::wstring out = q.dir;
	out += entryName;
	if (isFolder)
		out += (!q.dir.empty() && q.dir.back() == L'/') ? L'/' : L'\\';
	return out;
}

} // namespace dp::palette
