// Document Pane plugin for Notepad++ - unit tests: sort orders
// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "TestHelpers.h"

using namespace dp;
using namespace dp::test;

namespace {

// Opening order: c, a (untitled), b, D, new 2 (untitled)
void openSample(Fixture& f)
{
	f.open(1, L"C:\\zeta\\charlie.txt");
	f.open(2, L"new 1");
	f.open(3, L"C:\\alpha\\bravo.txt");
	f.open(4, L"C:\\mid\\Delta.txt");
	f.open(5, L"new 2");
}

} // namespace

TEST_CASE("Document Name: case-insensitive by displayed name")
{
	Fixture f;
	openSample(f);
	CHECK(f.names({ SortOrder::DocumentName, false }) ==
	      W({ L"bravo.txt", L"charlie.txt", L"Delta.txt", L"new 1", L"new 2" }));
}

TEST_CASE("Document Path: by full path, untitled documents by their name")
{
	Fixture f;
	openSample(f);
	// C:\alpha\bravo < C:\mid\Delta < C:\zeta\charlie < new 1 < new 2
	CHECK(f.names({ SortOrder::DocumentPath, false }) ==
	      W({ L"bravo.txt", L"Delta.txt", L"charlie.txt", L"new 1", L"new 2" }));
}

TEST_CASE("Opening Order")
{
	Fixture f;
	openSample(f);
	CHECK(f.names({ SortOrder::OpeningOrder, false }) ==
	      W({ L"charlie.txt", L"new 1", L"bravo.txt", L"Delta.txt", L"new 2" }));
}

TEST_CASE("Custom Sorting: new documents at the end, moveBefore, saved keys")
{
	Fixture f;
	openSample(f);
	const SortOptions custom{ SortOrder::CustomSorting, false };
	CHECK(f.names(custom) == W({ L"charlie.txt", L"new 1", L"bravo.txt", L"Delta.txt", L"new 2" }));

	CHECK(f.model.moveBefore(4, 1)); // Delta before charlie
	CHECK(f.names(custom) == W({ L"Delta.txt", L"charlie.txt", L"new 1", L"bravo.txt", L"new 2" }));

	CHECK(f.model.moveBefore(4, kNoDoc)); // Delta to the end
	CHECK(f.names(custom) == W({ L"charlie.txt", L"new 1", L"bravo.txt", L"new 2", L"Delta.txt" }));

	f.open(6, L"C:\\x\\echo.txt"); // new document goes to the end
	CHECK(f.names(custom).back() == L"echo.txt");

	// The order survives a restart through its keys (case-insensitive).
	const auto keys = f.model.customOrderKeys();
	Fixture g;
	g.open(10, L"C:\\x\\echo.txt");
	g.open(11, L"c:\\ZETA\\charlie.txt");
	g.open(12, L"C:\\mid\\Delta.txt");
	g.open(13, L"C:\\brand\\new.txt"); // not in the saved order
	g.open(14, L"new 1");
	g.model.applyCustomOrderKeys(keys);
	CHECK(g.names(custom) == W({ L"charlie.txt", L"new 1", L"Delta.txt", L"echo.txt", L"new.txt" }));
}

TEST_CASE("Untitled Documents First with every sort order")
{
	Fixture f;
	openSample(f);
	CHECK(f.names({ SortOrder::DocumentName, true }) ==
	      W({ L"new 1", L"new 2", L"bravo.txt", L"charlie.txt", L"Delta.txt" }));
	CHECK(f.names({ SortOrder::DocumentPath, true }) ==
	      W({ L"new 1", L"new 2", L"bravo.txt", L"Delta.txt", L"charlie.txt" }));
	CHECK(f.names({ SortOrder::OpeningOrder, true }) ==
	      W({ L"new 1", L"new 2", L"charlie.txt", L"bravo.txt", L"Delta.txt" }));
	// Ignored with Custom Sorting.
	CHECK(f.names({ SortOrder::CustomSorting, true }) ==
	      W({ L"charlie.txt", L"new 1", L"bravo.txt", L"Delta.txt", L"new 2" }));
}

TEST_CASE("An untitled document that gets saved moves to its normal place")
{
	Fixture f;
	openSample(f);
	const SortOptions o{ SortOrder::DocumentName, true };
	CHECK(f.names(o).front() == L"new 1");
	CHECK(f.model.find(2)->untitled);

	f.model.setPath(2, L"C:\\work\\aardvark.txt"); // save-as
	CHECK_FALSE(f.model.find(2)->untitled);
	CHECK(f.model.find(2)->folder == L"C:\\work");
	CHECK(f.names(o) == W({ L"new 2", L"aardvark.txt", L"bravo.txt", L"charlie.txt", L"Delta.txt" }));

	f.model.setPath(2, L"C:\\work\\zulu.txt"); // rename re-sorts too
	CHECK(f.names(o) == W({ L"new 2", L"bravo.txt", L"charlie.txt", L"Delta.txt", L"zulu.txt" }));
}

TEST_CASE("Natural number order")
{
	Fixture f;
	f.open(1, L"C:\\d\\file10.txt");
	f.open(2, L"C:\\d\\file2.txt");
	f.open(3, L"C:\\d\\File1.txt");
	f.open(4, L"C:\\d\\file20.txt");
	f.open(5, L"C:\\d\\file3.txt");
	CHECK(f.names({ SortOrder::DocumentName, false }) ==
	      W({ L"File1.txt", L"file2.txt", L"file3.txt", L"file10.txt", L"file20.txt" }));

	auto c = makeDefaultCollator();
	CHECK(c->compare(L"file2", L"file10") < 0);
	CHECK(c->compare(L"FILE2", L"file2") == 0);
	CHECK(c->compare(L"abc", L"ABD") < 0);
	CHECK(c->compare(L"new 9", L"new 10") < 0);
}

TEST_CASE("Portable collator (used on non-Windows builds)")
{
	PortableNaturalCollator c;
	CHECK(c.compare(L"file2", L"file10") < 0);
	CHECK(c.compare(L"file02", L"file2") == 0);
	CHECK(c.compare(L"Alpha", L"alpha") == 0);
	CHECK(c.compare(L"a", L"a1") < 0);
	CHECK(c.compare(L"a b", L"ab") < 0);
}

TEST_CASE("Sorting is stable for equal keys (opening order breaks ties)")
{
	Fixture f;
	f.open(1, L"C:\\b\\same.txt");
	f.open(2, L"C:\\a\\same.txt");
	// Display names are "same.txt" and "same.txt (2)".
	CHECK(f.names({ SortOrder::DocumentName, false }) == W({ L"same.txt", L"same.txt (2)" }));
	CHECK(f.names({ SortOrder::DocumentPath, false }) == W({ L"same.txt (2)", L"same.txt" }));
}
