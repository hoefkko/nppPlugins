// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Matching for the palette. Every word of the query must match the item's
// text or its detail (case-insensitive), in one of these ways, best first:
//
//   1. as a piece of the text: at the start, at a word start, or inside it,
//   2. fuzzy: its letters in order in the text, starting at a word start,
//      e.g. "dpc" finds "DocumentPaneDlg.cpp" and "sl" finds "Sort Lines",
//   3. as a piece of the detail (menu path, folder).
//
// The result also says which characters matched, for highlighting.

#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace dp::palette {

struct MatchResult
{
	int score = -1;              // -1: no match; otherwise higher is better
	std::vector<int> textHits;   // matched character indices in the text, sorted
	std::vector<int> detailHits; // matched character indices in the detail, sorted

	bool matched() const noexcept { return score >= 0; }
};

class Matcher
{
public:
	explicit Matcher(std::wstring_view query);

	bool empty() const noexcept { return _words.empty(); }
	// Typed characters without spaces (1 for "o").
	size_t letters() const noexcept;
	// An empty query matches everything with score 0 and no hits.
	MatchResult match(std::wstring_view text, std::wstring_view detail = {}) const;
	int score(std::wstring_view text, std::wstring_view detail = {}) const { return match(text, detail).score; }

private:
	std::wstring _whole;
	std::vector<std::wstring> _words; // folded
};

// Fuzzy part on its own: the letters of `word` (already folded) in order in
// `text`, the first one at a word start (start of the text, after a
// non-alphanumeric character, a lower-to-upper case change or a letter/digit
// change). Returns a raw score (higher is better) or -1, and the positions.
int fuzzyMatch(std::wstring_view text, std::wstring_view foldedText, std::wstring_view word, std::vector<int>& hits);

} // namespace dp::palette
