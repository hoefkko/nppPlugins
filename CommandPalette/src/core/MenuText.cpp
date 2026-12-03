// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "MenuText.h"

namespace dp::palette {

MenuText splitMenuText(std::wstring_view text)
{
	MenuText out;
	const size_t tab = text.find(L'\t');
	const std::wstring_view label = text.substr(0, tab);
	if (tab != std::wstring_view::npos)
		out.shortcut = std::wstring(text.substr(tab + 1));

	out.name.reserve(label.size());
	for (size_t i = 0; i < label.size(); ++i)
	{
		if (label[i] == L'&')
		{
			if (i + 1 < label.size() && label[i + 1] == L'&')
			{
				out.name.push_back(L'&');
				++i;
			}
			continue;
		}
		out.name.push_back(label[i]);
	}
	// trailing spaces (some translations have them)
	while (!out.name.empty() && out.name.back() == L' ')
		out.name.pop_back();
	return out;
}

std::wstring stripRecentFileNumber(std::wstring_view text)
{
	std::wstring s(text);
	size_t i = 0;
	while (i < s.size() && s[i] >= L'0' && s[i] <= L'9')
		++i;
	if (i > 0 && i + 1 < s.size() && s[i] == L':' && s[i + 1] == L' ')
		return s.substr(i + 2);
	return s;
}

} // namespace dp::palette
