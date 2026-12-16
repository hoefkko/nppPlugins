// Document Pane plugin for Notepad++ - unit tests: Previous/Next Document
// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "TestHelpers.h"

using namespace dp;
using namespace dp::test;

namespace {
void openFive(Fixture& f)
{
	f.open(1, L"C:\\d\\a.txt");
	f.open(2, L"C:\\d\\b.log");
	f.open(3, L"C:\\d\\c.txt");
	f.open(4, L"C:\\d\\d.log");
	f.open(5, L"C:\\d\\e.txt");
	f.list.setSortOptions({ SortOrder::DocumentName, false });
	f.list.rebuild();
}
} // namespace

TEST_CASE("Next and Previous follow the panel order and wrap around")
{
	Fixture f;
	openFive(f);
	CHECK(f.list.next(1) == 2);
	CHECK(f.list.next(4) == 5);
	CHECK(f.list.next(5) == 1); // wrap from last to first
	CHECK(f.list.previous(3) == 2);
	CHECK(f.list.previous(1) == 5); // wrap from first to last
}

TEST_CASE("Navigation follows the current sort order")
{
	Fixture f;
	openFive(f);
	f.model.moveBefore(5, 1); // custom: e a b c d
	f.list.setSortOptions({ SortOrder::CustomSorting, false });
	f.list.rebuild();
	CHECK(f.list.next(5) == 1);
	CHECK(f.list.previous(5) == 4);
}

TEST_CASE("Navigation moves through visible rows only")
{
	Fixture f;
	openFive(f);
	f.list.setFilterText(L"\\.txt$"); // a c e
	f.list.rebuild();
	CHECK(f.list.next(1) == 3);
	CHECK(f.list.next(5) == 1);
	CHECK(f.list.previous(1) == 5);
	CHECK(f.list.previous(3) == 1);
}

TEST_CASE("Hidden active document: Next starts at the top, Previous at the bottom")
{
	Fixture f;
	openFive(f);
	f.list.setFilterText(L"txt"); // b and d are hidden
	f.list.rebuild();
	CHECK(f.list.next(2) == 1);
	CHECK(f.list.previous(2) == 5);
	CHECK(f.list.next(kNoDoc) == 1);
}

TEST_CASE("Nothing visible: no target")
{
	Fixture f;
	openFive(f);
	f.list.setFilterText(L"nothing-matches-this");
	f.list.rebuild();
	CHECK(f.list.size() == 0);
	CHECK(f.list.next(1) == kNoDoc);
	CHECK(f.list.previous(1) == kNoDoc);
}

TEST_CASE("A single visible row wraps onto itself")
{
	Fixture f;
	openFive(f);
	f.list.setFilterText(L"^c");
	f.list.rebuild();
	CHECK(f.list.next(3) == 3);
	CHECK(f.list.previous(3) == 3);
}

TEST_CASE("rebuildIfNeeded tracks model changes")
{
	Fixture f;
	openFive(f);
	CHECK_FALSE(f.list.rebuildIfNeeded());
	f.open(6, L"C:\\d\\f.txt");
	CHECK(f.list.rebuildIfNeeded());
	CHECK(f.list.size() == 6);
	f.model.setModified(6, true); // flags and edits do not affect order
	CHECK_FALSE(f.list.rebuildIfNeeded());
	CHECK(f.model.setEditOrder({ 6 }));
	CHECK_FALSE(f.list.rebuildIfNeeded());
	// Except with Last Edit.
	f.list.setSortOptions({ SortOrder::LastEdit, false });
	f.list.rebuildIfNeeded();
	CHECK_FALSE(f.list.rebuildIfNeeded());
	CHECK(f.model.setEditOrder({ 3, 6 }));
	CHECK(f.list.rebuildIfNeeded());
	CHECK(f.list.rowOf(3) == 0);
	CHECK(f.list.rowOf(6) == 1);
}
