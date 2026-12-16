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

TEST_CASE("Tab Order: follows the tab bars, unplaced documents last, untitled first ignored")
{
	Fixture f;
	openSample(f);
	const SortOptions tab{ SortOrder::TabOrder, false };
	// No tab positions known yet: opening order.
	CHECK(f.names(tab) == W({ L"charlie.txt", L"new 1", L"bravo.txt", L"Delta.txt", L"new 2" }));

	CHECK(f.model.setTabOrder({ 5, 3, 1, 4, 2 }));
	CHECK(f.names(tab) == W({ L"new 2", L"bravo.txt", L"charlie.txt", L"Delta.txt", L"new 1" }));
	CHECK(f.names({ SortOrder::TabOrder, true }) == f.names(tab)); // Untitled Documents First is ignored

	// The same order again changes nothing (no rebuild of the list).
	const auto revision = f.model.revision();
	CHECK_FALSE(f.model.setTabOrder({ 5, 3, 1, 4, 2 }));
	CHECK(f.model.revision() == revision);

	// A tab is moved: bravo to the end.
	CHECK(f.model.setTabOrder({ 5, 1, 4, 2, 3 }));
	CHECK(f.names(tab) == W({ L"new 2", L"charlie.txt", L"Delta.txt", L"new 1", L"bravo.txt" }));

	// A new document stays last until its tab position is read; unknown IDs are skipped.
	f.open(6, L"C:\\x\\echo.txt");
	CHECK(f.names(tab).back() == L"echo.txt");
	CHECK(f.model.setTabOrder({ 6, 99, 5, 1, 4, 2, 3 }));
	CHECK(f.names(tab) == W({ L"echo.txt", L"new 2", L"charlie.txt", L"Delta.txt", L"new 1", L"bravo.txt" }));

	// Settings key.
	CHECK(sortOrderFromKey(sortOrderKey(SortOrder::TabOrder)) == SortOrder::TabOrder);
}

TEST_CASE("Last Edit: most recent first, unsaved changes count from when they were typed")
{
	constexpr FileTime kSecond = 1000 * kFileTimePerMs;
	Fixture f;
	openSample(f);
	const SortOptions byEdit{ SortOrder::LastEdit, false };
	CHECK(f.model.setFileTimes(1, 10 * kSecond, 100 * kSecond)); // charlie
	CHECK(f.model.setFileTimes(3, 90 * kSecond, 300 * kSecond)); // bravo
	CHECK(f.model.setFileTimes(4, 20 * kSecond, 200 * kSecond)); // Delta
	CHECK_FALSE(f.model.setFileTimes(4, 20 * kSecond, 200 * kSecond));
	// Never edited untitled documents have no time: last, in opening order.
	CHECK(f.names(byEdit) == W({ L"bravo.txt", L"Delta.txt", L"charlie.txt", L"new 1", L"new 2" }));

	// Typing in charlie and then in new 2 moves them up.
	f.model.setModified(1, true); // unsaved changes come before the other files
	CHECK(f.names(byEdit).front() == L"charlie.txt");
	CHECK_FALSE(f.model.noteEdit(1, 400 * kSecond)); // already on top
	CHECK(f.names(byEdit).front() == L"charlie.txt");
	f.model.setModified(5, true);
	CHECK(f.model.noteEdit(5, 410 * kSecond));
	CHECK(f.names(byEdit) == W({ L"new 2", L"charlie.txt", L"bravo.txt", L"Delta.txt", L"new 1" }));

	// More typing in the first one keeps the order: no rebuild of the list.
	const auto revision = f.model.editRevision();
	CHECK_FALSE(f.model.noteEdit(5, 420 * kSecond));
	CHECK(f.model.find(5)->lastEdit() == 420 * kSecond);
	CHECK_FALSE(f.model.noteEdit(5, 420 * kSecond + 100 * kFileTimePerMs)); // within the throttle time
	CHECK(f.model.find(5)->lastEdit() == 420 * kSecond);
	CHECK(f.model.editRevision() == revision);

	// The changes in charlie are undone: the file's own time counts again.
	CHECK(f.model.setModified(1, false));
	CHECK(f.model.editRevision() != revision);
	CHECK(f.names(byEdit) == W({ L"new 2", L"bravo.txt", L"Delta.txt", L"charlie.txt", L"new 1" }));

	// Delta is written by another program: above the other files without changes,
	// below the document with unsaved changes.
	CHECK(f.model.setFileTimes(4, 20 * kSecond, 500 * kSecond));
	CHECK(f.names(byEdit) == W({ L"new 2", L"Delta.txt", L"bravo.txt", L"charlie.txt", L"new 1" }));

	// Untitled Documents First applies.
	CHECK(f.names({ SortOrder::LastEdit, true }) ==
	      W({ L"new 2", L"new 1", L"Delta.txt", L"bravo.txt", L"charlie.txt" }));

	// Settings key.
	CHECK(sortOrderFromKey(sortOrderKey(SortOrder::LastEdit)) == SortOrder::LastEdit);
}

TEST_CASE("Last Edit: the edit history comes first, so documents with an edit bar stand together")
{
	constexpr FileTime kSecond = 1000 * kFileTimePerMs;
	Fixture f;
	openSample(f);
	const SortOptions byEdit{ SortOrder::LastEdit, false };
	f.model.setFileTimes(1, 1, 100 * kSecond); // charlie
	f.model.setFileTimes(3, 1, 300 * kSecond); // bravo
	f.model.setFileTimes(4, 1, 900 * kSecond); // Delta: a log that another program writes

	// charlie and new 2 were edited here; neither has a known edit time.
	CHECK(f.model.setEditOrder({ 1, 5 }));
	CHECK(f.names(byEdit) == W({ L"charlie.txt", L"new 2", L"Delta.txt", L"bravo.txt", L"new 1" }));
	const auto revision = f.model.editRevision();
	CHECK_FALSE(f.model.setEditOrder({ 1, 5 }));
	CHECK(f.model.editRevision() == revision);

	// The log is written again, and charlie is saved: nothing moves.
	f.model.setFileTimes(4, 1, 1000 * kSecond);
	f.model.setFileTimes(1, 1, 1100 * kSecond);
	f.model.setModified(1, true);
	f.model.setModified(1, false);
	CHECK(f.names(byEdit) == W({ L"charlie.txt", L"new 2", L"Delta.txt", L"bravo.txt", L"new 1" }));

	// Unsaved changes of long ago, no longer in the history: right after it.
	f.model.setModified(3, true);
	CHECK(f.names(byEdit) == W({ L"charlie.txt", L"new 2", L"bravo.txt", L"Delta.txt", L"new 1" }));

	// Untitled Documents First keeps that order in both groups.
	CHECK(f.names({ SortOrder::LastEdit, true }) ==
	      W({ L"new 2", L"new 1", L"charlie.txt", L"bravo.txt", L"Delta.txt" }));

	// The history is cleared: unsaved changes first, then the files' times.
	CHECK(f.model.setEditOrder({}));
	CHECK(f.names(byEdit) == W({ L"bravo.txt", L"charlie.txt", L"Delta.txt", L"new 1", L"new 2" }));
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

TEST_CASE("Separator row between the untitled documents and the others")
{
	Fixture f;
	openSample(f); // IDs 2 and 5 are untitled, 1, 3 and 4 are saved
	CHECK(f.names({ SortOrder::DocumentName, true }) ==
	      W({ L"new 1", L"new 2", L"bravo.txt", L"charlie.txt", L"Delta.txt" }));

	// Display rows: new 1, new 2, separator, bravo, charlie, Delta.
	CHECK(f.list.size() == 5);
	CHECK(f.list.displayCount() == 6);
	CHECK(f.list.separatorDisplayRow() == 2);
	CHECK(f.list.displayAt(0) == 2);
	CHECK(f.list.displayAt(1) == 5);
	CHECK(f.list.displayAt(2) == kNoDoc);
	CHECK(f.list.displayAt(3) == 3);
	CHECK(f.list.displayAt(5) == 4);
	CHECK(f.list.displayAt(6) == kNoDoc);
	CHECK(f.list.displayRowOf(5) == 1);
	CHECK(f.list.displayRowOf(3) == 3);
	CHECK(f.list.displayRowOf(4) == 5);
	CHECK(f.list.displayRowOf(99) == -1);
	// The document rows and Previous/Next do not know the separator.
	CHECK(f.list.rowOf(3) == 2);
	CHECK(f.list.next(5) == 3);
	CHECK(f.list.previous(3) == 5);

	// Not without "Untitled Documents First", and not where it does not apply.
	for (const SortOptions o : { SortOptions{ SortOrder::DocumentName, false }, SortOptions{ SortOrder::CustomSorting, true },
	                             SortOptions{ SortOrder::TabOrder, true } })
	{
		f.names(o);
		CHECK(f.list.separatorDisplayRow() == -1);
		CHECK(f.list.displayCount() == 5);
		CHECK(f.list.displayRowOf(4) == f.list.rowOf(4));
		CHECK(f.list.displayAt(2) == f.list.at(2));
	}

	// It follows the visible rows: the filter hides one untitled document...
	const SortOptions byName{ SortOrder::DocumentName, true };
	f.list.setFilterText(L"new 2|txt");
	CHECK(f.names(byName) == W({ L"new 2", L"bravo.txt", L"charlie.txt", L"Delta.txt" }));
	CHECK(f.list.separatorDisplayRow() == 1);
	// ...and there is no separator when only one of the two groups is visible.
	f.list.setFilterText(L"new");
	f.names(byName);
	CHECK(f.list.separatorDisplayRow() == -1);
	f.list.setFilterText(L"txt");
	f.names(byName);
	CHECK(f.list.separatorDisplayRow() == -1);
	f.list.setFilterText(L"");

	// No untitled documents left: no separator.
	f.model.setPath(2, L"C:\\work\\a.txt");
	f.model.setPath(5, L"C:\\work\\b.txt");
	f.names(byName);
	CHECK(f.list.separatorDisplayRow() == -1);
	CHECK(f.list.displayCount() == 5);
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

TEST_CASE("Tab Order: where a dragged tab has to end")
{
	// Five tabs, the tab at index 1 is dragged.
	CHECK(tabDropTarget(1, 0, 5) == 0); // in front of the first tab
	CHECK(tabDropTarget(1, 1, 5) == 1); // in front of itself: stays
	CHECK(tabDropTarget(1, 2, 5) == 1); // in front of its right neighbour: stays
	CHECK(tabDropTarget(1, 3, 5) == 2);
	CHECK(tabDropTarget(1, 5, 5) == 4); // at the end
	CHECK(tabDropTarget(1, 99, 5) == 4);
	CHECK(tabDropTarget(4, 0, 5) == 0);
	CHECK(tabDropTarget(4, 5, 5) == 4);
	CHECK(tabDropTarget(0, -3, 5) == 0);
	// Nothing sensible to do: the tab stays.
	CHECK(tabDropTarget(7, 0, 5) == 7);
	CHECK(tabDropTarget(0, 0, 0) == 0);
}
