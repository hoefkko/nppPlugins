// Document Pane plugin for Notepad++ - unit tests: shading formula and histories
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

TEST_CASE("Default shade colours are 50 % of the background")
{
	Settings s;
	CHECK(s.effectiveViewShade(kWhite) == makeColor(0xCD, 0xAC, 0xDA));
	CHECK(s.effectiveEditShade(kWhite) == makeColor(0x9E, 0xD6, 0xF4));
	const Color breezeDark = makeColor(0x23, 0x26, 0x29);
	CHECK(s.effectiveViewShade(breezeDark) == makeColor(0x5F, 0x3F, 0x6F));
	s.viewShade = makeColor(1, 2, 3);
	CHECK(s.effectiveViewShade(kWhite) == makeColor(1, 2, 3));
}

TEST_CASE("Only viewed")
{
	// hc = 4, document at view rank 1 (most recent): t = (4 - 1 + 1) / 4 = 1 -> full shade
	CHECK(ShadingHistory::computeBackground(4, 0, 1, 0, kWhite, kView, kEdit) == kView);
	// rank 2: t = 3/4 -> 255 + (200 - 255) * 0.75 = 213.75 -> 214; 255 + (100-255)*0.75 = 138.75 -> 139;
	//                    255 + (0 - 255) * 0.75 = 63.75 -> 64
	CHECK(ShadingHistory::computeBackground(4, 0, 2, 0, kWhite, kView, kEdit) == makeColor(214, 139, 64));
	// rank 4 (oldest): t = 1/4 -> 255 - 55/4 = 241.25 -> 241; 255 - 155/4 = 216.25 -> 216; 255 - 255/4 = 191.25 -> 191
	CHECK(ShadingHistory::computeBackground(4, 0, 4, 0, kWhite, kView, kEdit) == makeColor(241, 216, 191));
}

TEST_CASE("Viewed and edited")
{
	// hc = 4, viewRank = 2, ec = 3, editRank = 1:
	// v = 4 - 2 = 2, e = (3 - 1 + 1)^2 = 9, n = 11
	// shade R = (200*2 + 0*9) / 11 = 400/11 = 36
	// shade G = (100*2 + 100*9) / 11 = 100
	// shade B = (0*2 + 200*9) / 11 = 1800/11 = 163
	// t = (4 - 2 + 1) / 4 = 0.75
	// R = 255 + (36 - 255) * 0.75 = 90.75 -> 91
	// G = 255 + (100 - 255) * 0.75 = 138.75 -> 139
	// B = 255 + (163 - 255) * 0.75 = 186
	CHECK(ShadingHistory::computeBackground(4, 3, 2, 1, kWhite, kView, kEdit) == makeColor(91, 139, 186));

	// hc = 1, viewRank = 1, ec = 1, editRank = 1: v = 0, e = 1, n = 1 -> shade = edit colour, t = 1
	CHECK(ShadingHistory::computeBackground(1, 1, 1, 1, kWhite, kView, kEdit) == kEdit);
}

TEST_CASE("Edited but not viewed (t is clamped to 1)")
{
	// hc = 2, viewRank = 0, ec = 2, editRank = 2:
	// v = 2, e = (2 - 2 + 1)^2 = 1, n = 3
	// shade = ((200*2 + 0)/3, (100*2 + 100)/3, (0 + 200)/3) = (133, 100, 66)
	// t = (2 - 0 + 1) / 2 = 1.5 -> clamped to 1 -> background = shade
	CHECK(ShadingHistory::computeBackground(2, 2, 0, 2, kWhite, kView, kEdit) == makeColor(133, 100, 66));
}

TEST_CASE("Empty view history (hc == 0) uses t = 1")
{
	// hc = 0, ec = 1, editRank = 1: v = 0, e = 1, n = 1 -> shade = edit colour
	CHECK(ShadingHistory::computeBackground(0, 1, 0, 1, kWhite, kView, kEdit) == kEdit);
}

TEST_CASE("Empty histories: no tint")
{
	ShadingHistory h;
	CHECK(h.empty());
	CHECK_FALSE(h.background(42, kWhite, kView, kEdit).has_value());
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

	CHECK(h.background(5, kWhite, kView, kEdit) == kView);
	CHECK_FALSE(h.background(2, kWhite, kView, kEdit).has_value());

	h.remove(5);
	CHECK(h.viewRank(5) == 0);
	CHECK(h.viewRank(12) == 1);

	h.clear();
	CHECK(h.empty());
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
