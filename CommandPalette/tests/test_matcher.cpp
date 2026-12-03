// Command Palette plugin for Notepad++
// SPDX-License-Identifier: GPL-3.0-or-later
#include "doctest.h"

#include "core/Matcher.h"

using namespace dp::palette;

TEST_CASE("empty query matches everything")
{
	Matcher m(L"  ");
	CHECK(m.empty());
	CHECK(m.score(L"anything") == 0);
}

TEST_CASE("all words must match, in text or detail")
{
	Matcher m(L"wrap word");
	CHECK(m.score(L"Word wrap", L"View") > 0);
	CHECK(m.score(L"Wrap", L"View") == -1);
	Matcher m2(L"view wrap");
	CHECK(m2.score(L"Word wrap", L"View") > 0);
	CHECK(m2.score(L"Word wrap", L"Edit") == -1);
}

TEST_CASE("matches are case-insensitive")
{
	CHECK(Matcher(L"SAVE").score(L"Save All") > 0);
}

TEST_CASE("ranking: exact > prefix > word start > inside > detail")
{
	Matcher m(L"save");
	const int exact = m.score(L"Save");
	const int prefix = m.score(L"Save All");
	const int wordStart = m.score(L"Auto save");
	const int inside = m.score(L"Unsaved");
	const int detail = m.score(L"Close", L"Save menu");
	CHECK(exact > prefix);
	CHECK(prefix > wordStart);
	CHECK(wordStart > inside);
	CHECK(inside > detail);
	CHECK(detail > 0);
}

TEST_CASE("words together in order score higher")
{
	Matcher m(L"word wrap");
	CHECK(m.score(L"Word wrap") > m.score(L"Wrap long word"));
}

TEST_CASE("fuzzy: letters in order, starting at a word start")
{
	const MatchResult r = Matcher(L"dpc").match(L"DocumentPaneDlg.cpp");
	REQUIRE(r.matched());
	CHECK(r.textHits == std::vector<int>{ 0, 8, 16 }); // D, P(ane), c(pp)

	const MatchResult s = Matcher(L"sl").match(L"Sort Lines");
	REQUIRE(s.matched());
	CHECK(s.textHits == std::vector<int>{ 0, 5 });

	CHECK(Matcher(L"srtln").score(L"Sort Lines Lexicographically Ascending") > 0);
	CHECK(Matcher(L"ocu").score(L"DocumentPaneDlg.cpp") > 0);  // plain piece inside
	CHECK(Matcher(L"cum").score(L"Document") > 0);             // piece
	CHECK(Matcher(L"oct").score(L"Document") == -1);           // fuzzy must start at a word start
	CHECK(Matcher(L"tsl").score(L"Sort Lines") == -1);         // order matters
}

TEST_CASE("fuzzy: prefers word starts and runs of letters")
{
	std::vector<int> hits;
	const std::wstring text = L"Find in Files";
	const int r = fuzzyMatch(text, L"find in files", L"fif", hits);
	REQUIRE(r > 0);
	CHECK(hits == std::vector<int>{ 0, 5, 8 }); // F(ind) i(n) F(iles), not f-i-(f)iles inside "Find"
}

TEST_CASE("initials rank above pieces of words")
{
	// "of" must put Open File first.
	Matcher of(L"of");
	const int openFile = of.score(L"Open File");
	CHECK(openFile > of.score(L"Show End of Line"));
	CHECK(openFile > of.score(L"CoffeeScript"));
	CHECK(openFile > of.score(L"Microsoft Transact-SQL"));
	CHECK(openFile > of.score(L"Open All Recent Files"));       // a word skipped
	CHECK(openFile > of.score(L"Open Folder as Workspace..."));  // longer
	CHECK(of.score(L"Open All Recent Files") > of.score(L"Show End of Line"));
	CHECK(of.score(L"Show End of Line") > of.score(L"CoffeeScript")); // whole word > inside

	Matcher sl(L"sl");
	CHECK(sl.score(L"Sort Lines") > sl.score(L"Close All"));
	CHECK(sl.score(L"Sort Lines") > sl.score(L"Isolate"));

	Matcher fif(L"fif");
	CHECK(fif.score(L"Find in Files") > fif.score(L"Filter Info File"));   // a word skipped
	CHECK(fif.score(L"Find in Files") > fif.score(L"Using 5th Style"));
}

TEST_CASE("prefix and exact still come first")
{
	Matcher m(L"save");
	CHECK(m.score(L"Save") > m.score(L"Save All"));
	CHECK(m.score(L"Save All") > m.score(L"Select And Visit Everything"));
	CHECK(m.score(L"Select And Visit Everything") > m.score(L"Unsaved"));
	Matcher op(L"op");
	CHECK(op.score(L"Options") > op.score(L"Open Plugins Folder..."));
}

TEST_CASE("name matches outrank the menu path")
{
	Matcher m(L"edit");
	CHECK(m.score(L"Edit Selection") > m.score(L"Copy", L"Edit"));
	CHECK(m.score(L"Copy", L"Edit") > 0);
}

TEST_CASE("hits for plain pieces and detail")
{
	const MatchResult r = Matcher(L"wrap view").match(L"Word wrap", L"View");
	REQUIRE(r.matched());
	CHECK(r.textHits == std::vector<int>{ 5, 6, 7, 8 });
	CHECK(r.detailHits == std::vector<int>{ 0, 1, 2, 3 });
	CHECK(Matcher(L"").match(L"x").textHits.empty());
	CHECK(Matcher(L"zz").match(L"Word").textHits.empty());
}

TEST_CASE("camel case and digits are word starts")
{
	std::vector<int> hits;
	CHECK(fuzzyMatch(L"utf8Bom", L"utf8bom", L"8b", hits) > 0);
	CHECK(hits == std::vector<int>{ 3, 4 });
}

TEST_CASE("one letter: the shorter name wins")
{
	Matcher o(L"o");
	CHECK(o.letters() == 1);
	CHECK(Matcher(L" of  x").letters() == 3);
	CHECK(o.score(L"Open...") > o.score(L"Open File"));
	CHECK(o.score(L"Open...") > o.score(L"Open Containing Folder in Explorer"));
}
