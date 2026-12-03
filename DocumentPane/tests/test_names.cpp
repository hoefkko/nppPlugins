// Document Pane plugin for Notepad++ - unit tests: "name (2)" disambiguation
// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "TestHelpers.h"

using namespace dp;
using namespace dp::test;

namespace {
std::wstring nameOf(Fixture& f, DocId id)
{
	return f.model.find(id)->displayName;
}
} // namespace

TEST_CASE("Same file name in different folders gets a counter")
{
	Fixture f;
	f.open(1, L"C:\\a\\server.log");
	CHECK(nameOf(f, 1) == L"server.log");
	f.open(2, L"C:\\b\\server.log");
	f.open(3, L"D:\\c\\Server.LOG"); // file names are case-insensitive on Windows
	f.open(4, L"C:\\a\\other.log");
	CHECK(nameOf(f, 1) == L"server.log");
	CHECK(nameOf(f, 2) == L"server.log (2)");
	CHECK(nameOf(f, 3) == L"Server.LOG (3)");
	CHECK(nameOf(f, 4) == L"other.log");
}

TEST_CASE("Closing documents renumbers and removes the counter")
{
	Fixture f;
	f.open(1, L"C:\\a\\server.log");
	f.open(2, L"C:\\b\\server.log");
	f.open(3, L"C:\\c\\server.log");

	f.model.remove(2);
	CHECK(nameOf(f, 1) == L"server.log");
	CHECK(nameOf(f, 3) == L"server.log (2)");

	f.model.remove(1); // the first one closes: the remaining one loses its counter
	CHECK(nameOf(f, 3) == L"server.log");

	f.open(4, L"C:\\d\\server.log"); // opened later -> gets the counter
	CHECK(nameOf(f, 3) == L"server.log");
	CHECK(nameOf(f, 4) == L"server.log (2)");
}

TEST_CASE("Renames join and leave groups")
{
	Fixture f;
	f.open(1, L"C:\\a\\server.log");
	f.open(2, L"C:\\b\\client.log");
	f.model.setPath(2, L"C:\\b\\server.log");
	CHECK(nameOf(f, 2) == L"server.log (2)");
	f.model.setPath(1, L"C:\\a\\renamed.log");
	CHECK(nameOf(f, 1) == L"renamed.log");
	CHECK(nameOf(f, 2) == L"server.log");
}

TEST_CASE("Untitled documents keep their Notepad++ name")
{
	Fixture f;
	f.open(1, L"new 1");
	f.open(2, L"new 2");
	CHECK(nameOf(f, 1) == L"new 1");
	CHECK(nameOf(f, 2) == L"new 2");
	CHECK(f.model.find(1)->untitled);
	CHECK(f.model.find(1)->folder.empty());
	// save-as
	f.model.setPath(1, L"C:\\x\\new 2");
	CHECK_FALSE(f.model.find(1)->untitled);
	CHECK(nameOf(f, 1) == L"new 2");
}

TEST_CASE("A document open in both views is one row")
{
	Fixture f;
	CHECK(f.model.add(7, L"C:\\a\\x.txt"));
	CHECK_FALSE(f.model.add(7, L"C:\\a\\x.txt")); // same buffer ID from the other view
	CHECK(f.model.size() == 1);
	CHECK(nameOf(f, 7) == L"x.txt");
}
