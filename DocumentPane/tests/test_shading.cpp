// Document Pane plugin for Notepad++ - unit tests: shading colours and histories
// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"

#include "core/Settings.h"
#include "core/ShadingHistory.h"

using namespace dp;

namespace {
constexpr Color kWhite = makeColor(255, 255, 255);
constexpr Color kView = makeColor(200, 100, 0);   // simple numbers for hand calculation
constexpr Color kEdit = makeColor(0, 100, 200);
} // namespace

TEST_CASE("Default tint colour is 50 % of the background")
{
	Settings s;
	CHECK(s.effectiveViewShade(kWhite) == makeColor(0xCD, 0xAC, 0xDA));
	const Color breezeDark = makeColor(0x23, 0x26, 0x29);
	CHECK(s.effectiveViewShade(breezeDark) == makeColor(0x5F, 0x3F, 0x6F));
	s.viewShade = makeColor(1, 2, 3);
	CHECK(s.effectiveViewShade(kWhite) == makeColor(1, 2, 3));
}

TEST_CASE("Empty histories: no tint, no bar")
{
	ShadingHistory h;
	CHECK(h.empty());
	CHECK_FALSE(h.viewTint(42, kWhite, kView).has_value());
	CHECK_FALSE(h.editBar(42, kWhite, kEdit).has_value());
}

TEST_CASE("Histories: most recent first, at most 10, removal, clear")
{
	ShadingHistory h;
	for (DocId id = 1; id <= 12; ++id)
		h.touchView(id);
	CHECK(h.viewHistory().size() == 10);
	CHECK(h.viewRank(12) == 1);
	CHECK(h.viewRank(3) == 10);
	CHECK(h.viewRank(2) == 0); // dropped
	h.touchView(5);
	CHECK(h.viewRank(5) == 1);
	CHECK(h.viewRank(12) == 2);

	CHECK(h.viewTint(5, kWhite, kView) == kView);
	CHECK_FALSE(h.viewTint(2, kWhite, kView).has_value());

	h.remove(5);
	CHECK(h.viewRank(5) == 0);
	CHECK(h.viewRank(12) == 1);

	h.clear();
	CHECK(h.empty());
}

TEST_CASE("Viewed and edited are shown apart, in three strengths")
{
	ShadingHistory h;
	for (DocId id = 10; id >= 1; --id)
		h.touchView(id); // document N has view rank N
	h.touchEdit(4, 1000);
	h.touchEdit(20, 2000); // edited, not viewed

	for (DocId id = 1; id <= 3; ++id)
		CHECK(h.viewTint(id, kWhite, kView) == kView);
	for (DocId id = 4; id <= 6; ++id)
		CHECK(h.viewTint(id, kWhite, kView) == mixColors(kWhite, kView, 0.55));
	for (DocId id = 7; id <= 10; ++id)
		CHECK(h.viewTint(id, kWhite, kView) == mixColors(kWhite, kView, 0.25));

	// Editing does not change the tint, and a document that was only edited has none.
	CHECK_FALSE(h.viewTint(20, kWhite, kView).has_value());
	CHECK(h.editBar(20, kWhite, kEdit) == kEdit);
	CHECK(h.editBar(4, kWhite, kEdit) == kEdit);
	CHECK_FALSE(h.editBar(1, kWhite, kEdit).has_value());

	for (DocId id = 31; id <= 35; ++id)
		h.touchEdit(id, 3000);
	CHECK(h.editBar(20, kWhite, kEdit) == mixColors(kWhite, kEdit, 0.65)); // rank 6
	CHECK(h.editBar(4, kWhite, kEdit) == mixColors(kWhite, kEdit, 0.4));   // rank 7
}

TEST_CASE("Colour of the edit bar: by list background, or the chosen colour")
{
	Settings s;
	CHECK(s.effectiveEditBar(kWhite) == kEditBarOnLight);
	CHECK(s.effectiveEditBar(makeColor(0x3F, 0x3F, 0x3F)) == kEditBarOnDark);
	s.editShade = makeColor(1, 2, 3);
	CHECK(s.effectiveEditBar(kWhite) == makeColor(1, 2, 3));
}

TEST_CASE("Edit history is throttled per document (500 ms)")
{
	ShadingHistory h;
	CHECK(h.touchEdit(1, 1000));
	CHECK(h.touchEdit(2, 1100));
	CHECK(h.editRank(2) == 1);
	CHECK_FALSE(h.touchEdit(1, 1400)); // within 500 ms of its last update
	CHECK(h.editRank(1) == 2);
	CHECK(h.touchEdit(1, 1500)); // 500 ms later
	CHECK(h.editRank(1) == 1);
}

TEST_CASE("Colour mixing")
{
	CHECK(mixColors(kWhite, kView, 0.0) == kWhite);
	CHECK(mixColors(kWhite, kView, 1.0) == kView);
	CHECK(mixColors(makeColor(0, 0, 0), makeColor(100, 200, 255), 0.5) == makeColor(50, 100, 128));
	CHECK(mixHalf(makeColor(0, 0, 0), makeColor(100, 201, 255)) == makeColor(50, 100, 127));
}
