// Command Palette plugin for Notepad++
// SPDX-License-Identifier: GPL-3.0-or-later
#include "doctest.h"

#include "core/UsageHistory.h"

using namespace dp::palette;

TEST_CASE("used entries get a bonus, recent and frequent ones more")
{
	UsageHistory h;
	CHECK(h.bonus(L"a") == 0);
	h.record(L"a");
	h.record(L"b");
	CHECK(h.bonus(L"b") > h.bonus(L"a")); // more recent
	h.record(L"a");
	h.record(L"a");
	CHECK(h.bonus(L"a") > h.bonus(L"b")); // more frequent and now more recent
	CHECK(h.recencyRank(L"a") == 0);
	CHECK(h.recencyRank(L"b") == 1);
	CHECK(h.recencyRank(L"zzz") == -1);
}

TEST_CASE("usage round-trips through text lines")
{
	UsageHistory h;
	h.record(L"File \u203a Save");
	h.record(L"View \u203a Word wrap");
	h.record(L"File \u203a Save");
	UsageHistory g;
	g.deserialize(h.serialize());
	CHECK(g.size() == 2);
	CHECK(g.bonus(L"File \u203a Save") == h.bonus(L"File \u203a Save"));
	CHECK(g.recencyRank(L"File \u203a Save") == 0);
	g.deserialize({ L"garbage", L"x\ty\tz", L"" });
	CHECK(g.size() == 0);
}

TEST_CASE("history is capped")
{
	UsageHistory h;
	for (size_t i = 0; i < UsageHistory::kMaxEntries + 20; ++i)
		h.record(L"k" + std::to_wstring(i));
	CHECK(h.size() == UsageHistory::kMaxEntries);
	CHECK(h.bonus(L"k0") == 0); // the oldest were dropped
	CHECK(h.bonus(L"k" + std::to_wstring(UsageHistory::kMaxEntries + 19)) > 0);
}
