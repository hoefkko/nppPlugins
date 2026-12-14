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

	// The filter matches the file name as the list shows it: not the counter
	// that other plugins get, and not the folder (without a slash).
	f.list.setFilterText(L"\\(2\\)");
	CHECK(f.names({ SortOrder::DocumentName, false }).empty());
	f.list.setFilterText(L"b");
	CHECK(f.names({ SortOrder::DocumentName, false }).empty());

	f.list.setFilterText(L"");
	CHECK(f.names({ SortOrder::DocumentName, false }).size() == 4);
}

TEST_CASE("A slash in the filter matches the full path")
{
	DocumentFilter f;
	f.setText(L"conf");
	CHECK_FALSE(f.matchesPath());
	CHECK_FALSE(f.matches(L"app.xml", L"C:\\server\\conf\\app.xml"));

	// Each slash stands for either separator; the rest is still a regular expression.
	f.setText(L"conf/");
	CHECK(f.matchesPath());
	CHECK(f.isRegex());
	CHECK(f.matches(L"app.xml", L"C:\\server\\conf\\app.xml"));
	CHECK(f.matches(L"app.xml", L"C:/server/CONF/app.xml"));
	CHECK_FALSE(f.matches(L"conf.xml", L"C:\\server\\conf.xml"));

	f.setText(L"server/conf/.*\\.xml$");
	CHECK(f.matches(L"app.xml", L"C:\\server\\conf\\app.xml"));
	CHECK_FALSE(f.matches(L"app.txt", L"C:\\server\\conf\\app.txt"));
	CHECK_FALSE(f.matches(L"app.xml", L"C:\\client\\conf\\app.xml"));

	// An untitled document has no folder: its "path" is its name.
	f.setText(L"/");
	CHECK(f.matches(L"app.xml", L"C:\\server\\conf\\app.xml"));
	CHECK_FALSE(f.matches(L"new 1", L"new 1"));

	// Not a valid regular expression: substring match, separators still alike.
	f.setText(L"conf/(app");
	CHECK_FALSE(f.isRegex());
	CHECK(f.matches(L"(app).xml", L"C:\\server\\conf\\(app).xml"));
	CHECK(f.matches(L"(app).xml", L"C:/server/conf/(APP).xml"));
	CHECK_FALSE(f.matches(L"app.xml", L"C:\\server\\conf\\app.xml"));
}

TEST_CASE("The list filters by path with a slash")
{
	Fixture f;
	f.open(1, L"C:\\work\\server\\conf\\app.xml");
	f.open(2, L"C:\\work\\client\\conf\\app.xml");
	f.open(3, L"C:\\work\\server\\main.cpp");
	f.open(4, L"new 1");
	f.list.setFilterText(L"server/");
	f.list.rebuild();
	CHECK(f.list.rows() == std::vector<DocId>{ 1, 3 });
	f.list.setFilterText(L"server");
	f.list.rebuild();
	CHECK(f.list.rows().empty()); // no slash: the name only
}
