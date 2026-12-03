// Command Palette plugin for Notepad++
// SPDX-License-Identifier: GPL-3.0-or-later
#include "doctest.h"

#include "core/MenuText.h"

using namespace dp::palette;

TEST_CASE("menu text: accelerators and shortcut")
{
	MenuText t = splitMenuText(L"&Save\tCtrl+S");
	CHECK(t.name == L"Save");
	CHECK(t.shortcut == L"Ctrl+S");

	t = splitMenuText(L"Find && &Replace...");
	CHECK(t.name == L"Find & Replace...");
	CHECK(t.shortcut.empty());

	t = splitMenuText(L"Word wrap  ");
	CHECK(t.name == L"Word wrap");
}

TEST_CASE("recent file entries lose their number")
{
	CHECK(stripRecentFileNumber(splitMenuText(L"&1: C:\\R&&D\\a.txt").name) == L"C:\\R&D\\a.txt");
	CHECK(stripRecentFileNumber(L"10: b.txt") == L"b.txt");
	CHECK(stripRecentFileNumber(L"plain.txt") == L"plain.txt");
	CHECK(stripRecentFileNumber(L"2024: notes") == L"notes");
}
