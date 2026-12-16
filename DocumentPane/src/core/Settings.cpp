// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "Settings.h"
#include "IniFile.h"
#include "ShadingHistory.h"

#include <cwchar>

namespace dp {

namespace {
constexpr const wchar_t* kGeneral = L"General";
constexpr const wchar_t* kShading = L"Shading";
constexpr const wchar_t* kCustomOrder = L"CustomOrder";
constexpr const wchar_t* kViewHistory = L"ViewHistory";
constexpr const wchar_t* kEditHistory = L"EditHistory";
constexpr const wchar_t* kEditTimes = L"EditTimes";

// "<time>|<key>"; a time of 0 is never stored, so it stands for a bad entry.
std::pair<FileTime, std::wstring> parseEditTime(const std::wstring& s)
{
	FileTime t = 0;
	size_t i = 0;
	for (; i < s.size() && i < 19 && s[i] >= L'0' && s[i] <= L'9'; ++i)
		t = t * 10 + static_cast<FileTime>(s[i] - L'0');
	if (i == 0 || i + 1 >= s.size() || s[i] != L'|')
		return {};
	return { t, s.substr(i + 1) };
}
} // namespace

Color Settings::effectiveEditBar(Color listBackground) const
{
	if (editShade)
		return *editShade;
	const int luminance =
	    (colorRed(listBackground) * 299 + colorGreen(listBackground) * 587 + colorBlue(listBackground) * 114) / 1000;
	return luminance < 128 ? kEditBarOnDark : kEditBarOnLight;
}

Color Settings::mixHalf(Color a, Color b)
{
	return dp::mixHalf(a, b);
}

std::wstring Settings::colorToString(Color c)
{
	wchar_t buf[16];
	std::swprintf(buf, 16, L"#%02X%02X%02X", colorRed(c), colorGreen(c), colorBlue(c));
	return buf;
}

std::optional<Color> Settings::colorFromString(const std::wstring& s)
{
	if (s.size() != 7 || s[0] != L'#')
		return std::nullopt;
	unsigned v = 0;
	for (size_t i = 1; i < 7; ++i)
	{
		const wchar_t c = s[i];
		unsigned d;
		if (c >= L'0' && c <= L'9')
			d = static_cast<unsigned>(c - L'0');
		else if (c >= L'a' && c <= L'f')
			d = static_cast<unsigned>(c - L'a' + 10);
		else if (c >= L'A' && c <= L'F')
			d = static_cast<unsigned>(c - L'A' + 10);
		else
			return std::nullopt;
		v = (v << 4) | d;
	}
	return makeColor(static_cast<int>((v >> 16) & 0xFF), static_cast<int>((v >> 8) & 0xFF), static_cast<int>(v & 0xFF));
}

bool Settings::load(const std::filesystem::path& file)
{
	IniFile ini;
	if (!ini.load(file))
		return false;

	shadingEnabled = ini.getBool(kShading, L"Enabled", shadingEnabled);
	viewShade = colorFromString(ini.get(kShading, L"ViewedColor", L"auto"));
	editShade = colorFromString(ini.get(kShading, L"ModifiedColor", L"auto"));

	sort.order = sortOrderFromKey(ini.get(kGeneral, L"SortBy"), sort.order);
	sort.untitledFirst = ini.getBool(kGeneral, L"UntitledFirst", sort.untitledFirst);
	showToolbar = ini.getBool(kGeneral, L"ShowToolbar", showToolbar);
	closeButtonOnHover = ini.getBool(kGeneral, L"CloseButtonOnHover", closeButtonOnHover);
	middleClickCloses = ini.getBool(kGeneral, L"MiddleClickCloses", middleClickCloses);
	panelVisible = ini.getBool(kGeneral, L"PanelVisible", panelVisible);

	customOrder = ini.getList(kCustomOrder);
	viewHistory = ini.getList(kViewHistory);
	editHistory = ini.getList(kEditHistory);
	editTimes.clear();
	for (const auto& s : ini.getList(kEditTimes))
		if (auto entry = parseEditTime(s); entry.first != 0)
			editTimes.push_back(std::move(entry));
	return true;
}

bool Settings::save(const std::filesystem::path& file) const
{
	IniFile ini;
	ini.setBool(kGeneral, L"PanelVisible", panelVisible);
	ini.set(kGeneral, L"SortBy", sortOrderKey(sort.order));
	ini.setBool(kGeneral, L"UntitledFirst", sort.untitledFirst);
	ini.setBool(kGeneral, L"ShowToolbar", showToolbar);
	ini.setBool(kGeneral, L"CloseButtonOnHover", closeButtonOnHover);
	ini.setBool(kGeneral, L"MiddleClickCloses", middleClickCloses);

	ini.setBool(kShading, L"Enabled", shadingEnabled);
	ini.set(kShading, L"ViewedColor", viewShade ? colorToString(*viewShade) : L"auto");
	ini.set(kShading, L"ModifiedColor", editShade ? colorToString(*editShade) : L"auto");

	ini.setList(kCustomOrder, customOrder);
	ini.setList(kViewHistory, viewHistory);
	ini.setList(kEditHistory, editHistory);
	std::vector<std::wstring> times;
	for (const auto& [time, key] : editTimes)
		times.push_back(std::to_wstring(time) + L"|" + key);
	ini.setList(kEditTimes, times);
	return ini.save(file);
}

} // namespace dp
