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

namespace {
std::wstring hintOf(Fixture& f, DocId id)
{
	return f.model.find(id)->folderHint;
}
} // namespace

TEST_CASE("Folder hint: the shortest end of the folder that tells same-named files apart")
{
	Fixture f;
	f.open(1, L"C:\\work\\server\\conf\\app.xml");
	CHECK(hintOf(f, 1).empty()); // the name is not shared

	f.open(2, L"C:\\work\\client\\conf\\app.xml");
	CHECK(hintOf(f, 1) == L"server\\conf");
	CHECK(hintOf(f, 2) == L"client\\conf");

	// Each document takes only what it needs.
	f.open(3, L"D:\\other\\App.XML");
	CHECK(hintOf(f, 3) == L"other");
	CHECK(hintOf(f, 1) == L"server\\conf");

	// Other names and untitled documents get none.
	f.open(4, L"C:\\work\\server\\conf\\other.xml");
	f.open(5, L"new 1");
	CHECK(hintOf(f, 4).empty());
	CHECK(hintOf(f, 5).empty());

	// The counter names stay as they were (sorting, other plugins).
	CHECK(nameOf(f, 2) == L"app.xml (2)");

	// The group shrinks to one: the hint goes.
	f.model.remove(2);
	f.model.remove(3);
	CHECK(hintOf(f, 1).empty());
}

TEST_CASE("Folder hint: case-insensitive, whole folder when one folder is the end of the other")
{
	Fixture f;
	f.open(1, L"C:\\conf\\app.xml");
	f.open(2, L"C:\\work\\CONF\\app.xml");
	// "conf" is shared (ignoring case); the first has nothing more than its drive.
	CHECK(hintOf(f, 1) == L"C:\\conf");
	CHECK(hintOf(f, 2) == L"work\\CONF");

	// Same folder name on two drives.
	Fixture g;
	g.open(1, L"C:\\data\\log.txt");
	g.open(2, L"D:\\data\\log.txt");
	CHECK(hintOf(g, 1) == L"C:\\data");
	CHECK(hintOf(g, 2) == L"D:\\data");

	// A rename joins and leaves the group.
	g.open(3, L"D:\\x\\other.txt");
	g.model.setPath(3, L"D:\\x\\log.txt");
	CHECK(hintOf(g, 3) == L"x");
	g.model.setPath(3, L"D:\\x\\different.txt");
	CHECK(hintOf(g, 3).empty());
	CHECK(hintOf(g, 1) == L"C:\\data");
}
