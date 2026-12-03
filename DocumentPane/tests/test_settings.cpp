// Document Pane plugin for Notepad++ - unit tests: settings storage
// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"

#include "IniFile.h"
#include "core/Settings.h"

#include <filesystem>

using namespace dp;

TEST_CASE("Settings round trip, including non-ASCII and long paths")
{
	Settings s;
	s.shadingEnabled = false;
	s.viewShade = makeColor(0x12, 0x34, 0x56);
	s.sort = { SortOrder::CustomSorting, true };
	s.showToolbar = false;
	s.closeButtonOnHover = true;
	s.middleClickCloses = true;
	s.panelVisible = true;
	const std::wstring longPath = L"C:\\" + std::wstring(300, L'x') + L"\\f\u00EBl\u00E9 \u4E2D.txt";
	s.customOrder = { longPath, L"new 1" };
	s.viewHistory = { L"C:\\a.txt" };
	s.editHistory = { L"new 1", L"C:\\b.txt" };

	const auto file = std::filesystem::temp_directory_path() / "DocumentPane_test.ini";
	REQUIRE(s.save(file));

	Settings t;
	REQUIRE(t.load(file));
	CHECK(t.shadingEnabled == false);
	CHECK(t.viewShade == s.viewShade);
	CHECK_FALSE(t.editShade.has_value());
	CHECK(t.sort == s.sort);
	CHECK(t.showToolbar == false);
	CHECK(t.closeButtonOnHover);
	CHECK(t.middleClickCloses);
	CHECK(t.panelVisible);
	CHECK(t.customOrder == s.customOrder);
	CHECK(t.viewHistory == s.viewHistory);
	CHECK(t.editHistory == s.editHistory);
	std::filesystem::remove(file);
}

TEST_CASE("Defaults when the file does not exist")
{
	Settings s;
	CHECK_FALSE(s.load(std::filesystem::temp_directory_path() / "DocumentPane_does_not_exist.ini"));
	CHECK(s.shadingEnabled);
	CHECK(s.sort.order == SortOrder::DocumentName);
	CHECK_FALSE(s.sort.untitledFirst);
	CHECK(s.showToolbar);
	CHECK_FALSE(s.closeButtonOnHover);
	CHECK_FALSE(s.middleClickCloses);
}

TEST_CASE("Colour strings")
{
	CHECK(Settings::colorToString(makeColor(0x9B, 0x59, 0xB6)) == L"#9B59B6");
	CHECK(Settings::colorFromString(L"#9b59b6") == makeColor(0x9B, 0x59, 0xB6));
	CHECK_FALSE(Settings::colorFromString(L"auto").has_value());
	CHECK_FALSE(Settings::colorFromString(L"#12345").has_value());
}

TEST_CASE("INI parsing")
{
	IniFile ini;
	ini.parse("\xEF\xBB\xBF; comment\r\n[General]\r\nSortBy = path \r\nFlag=yes\r\n\r\n[Other]\nKey=a=b\n");
	CHECK(ini.get(L"general", L"sortby") == L"path");
	CHECK(ini.getBool(L"General", L"Flag", false));
	CHECK(ini.get(L"Other", L"Key") == L"a=b");
	CHECK(ini.get(L"Missing", L"Key", L"def") == L"def");
}
