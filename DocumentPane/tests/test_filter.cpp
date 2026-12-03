// Document Pane plugin for Notepad++ - unit tests: filter
// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "TestHelpers.h"

#include "core/DocumentFilter.h"

using namespace dp;
using namespace dp::test;

TEST_CASE("Empty filter matches everything")
{
	DocumentFilter f;
	CHECK(f.empty());
	CHECK(f.matches(L"anything"));
	CHECK(f.matches(L""));
}

TEST_CASE("Case-insensitive regular expression, contains semantics")
{
	DocumentFilter f;
	f.setText(L"^serv.*\\.LOG$");
	CHECK(f.isRegex());
	CHECK(f.matches(L"server.log"));
	CHECK(f.matches(L"SERVER.LOG"));
	CHECK_FALSE(f.matches(L"myserver.log"));

	f.setText(L"log");
	CHECK(f.matches(L"server.LOG"));
	CHECK(f.matches(L"catalog.txt"));
	CHECK_FALSE(f.matches(L"readme.md"));

	f.setText(L"\\d+");
	CHECK(f.matches(L"new 12"));
	CHECK_FALSE(f.matches(L"notes.txt"));
}

TEST_CASE("Invalid regular expression falls back to a case-insensitive substring")
{
	DocumentFilter f;
	f.setText(L"main.cpp(");
	CHECK_FALSE(f.isRegex());
	CHECK(f.matches(L"MAIN.CPP(1)"));
	CHECK_FALSE(f.matches(L"main.cpp"));

	f.setText(L"[abc");
	CHECK_FALSE(f.isRegex());
	CHECK(f.matches(L"x[ABC]"));
	CHECK_FALSE(f.matches(L"abc"));

	f.setText(L"*.txt");
	CHECK_FALSE(f.isRegex());
	CHECK(f.matches(L"list*.TXT"));
	CHECK_FALSE(f.matches(L"list.txt"));
}

TEST_CASE("The list shows only matching rows and keeps the sort order")
{
	Fixture f;
	f.open(1, L"C:\\a\\server.log");
	f.open(2, L"C:\\a\\client.cpp");
	f.open(3, L"C:\\b\\server.log"); // "server.log (2)"
	f.open(4, L"new 1");
	f.list.setFilterText(L"server");
	CHECK(f.names({ SortOrder::DocumentName, false }) == W({ L"server.log", L"server.log (2)" }));
	CHECK(f.list.rowOf(2) == -1);
	CHECK(f.list.rowOf(3) == 1);

	// The filter matches the displayed name, including the counter.
	f.list.setFilterText(L"\\(2\\)");
	CHECK(f.names({ SortOrder::DocumentName, false }) == W({ L"server.log (2)" }));

	f.list.setFilterText(L"");
	CHECK(f.names({ SortOrder::DocumentName, false }).size() == 4);
}
