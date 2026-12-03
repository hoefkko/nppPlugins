// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "Matcher.h"

#include "StringUtil.h"

#include <algorithm>
#include <climits>
#include <cwctype>

namespace dp::palette {

namespace {

constexpr size_t kMaxFuzzyText = 512; // longer texts: only the first part takes part in fuzzy matching
constexpr size_t kMaxFuzzyWord = 64;

constexpr int kCharScore = 1;
constexpr int kBoundaryBonus = 8;
constexpr int kConsecutiveBonus = 5;
constexpr int kGapPenalty = 1;
constexpr int kStartBonus = 4;

bool isAlnum(wchar_t c)
{
	return std::iswalnum(static_cast<std::wint_t>(c)) != 0;
}

bool isUpper(wchar_t c)
{
	return std::iswupper(static_cast<std::wint_t>(c)) != 0;
}

bool isLower(wchar_t c)
{
	return std::iswlower(static_cast<std::wint_t>(c)) != 0;
}

bool isDigit(wchar_t c)
{
	return c >= L'0' && c <= L'9';
}

// A word starts at the start of the text, after a separator, at a change
// from lower to upper case ("Pane" in "DocumentPane") and at a change
// between letters and digits.
bool isWordStart(std::wstring_view text, size_t i)
{
	if (i == 0)
		return true;
	const wchar_t prev = text[i - 1];
	const wchar_t cur = text[i];
	if (!isAlnum(cur))
		return false;
	if (!isAlnum(prev))
		return true;
	if (isLower(prev) && isUpper(cur))
		return true;
	return isDigit(prev) != isDigit(cur);
}

// Scores of the ways a query word can match a name (higher is better).
// Matches at word starts count far more than pieces inside words, so "of"
// ranks "Open File" (initials) above "Show End of Line" and "CoffeeScript".
constexpr int kScorePrefix = 90;        // the name starts with the word
constexpr int kScoreInitialsFirst = 80; // initials from the first word on: "of" -> Open File
constexpr int kScoreNoSkipBonus = 5;    //   ... of words that follow each other
constexpr int kScoreInitials = 70;      // initials, not from the first word
constexpr int kScoreWholeWord = 65;     // the word itself: "of" -> "Show End of Line"
constexpr int kScoreWordStart = 60;     // a word starts with it: "lin" -> "Show End of Line"
constexpr int kScoreFuzzyMax = 55;      // letters in order, partly at word starts
constexpr int kScoreFuzzyMin = 15;
constexpr int kScoreInside = 15;        // a piece inside a word: "of" -> "CoffeeScript"
constexpr int kScoreDetail = 3;         // only in the menu path / folder

bool isWordEnd(std::wstring_view text, size_t end)
{
	return end >= text.size() || !isAlnum(text[end]) || isWordStart(text, end);
}

// Best plain occurrence of `word` in `text`; 0 if there is none.
int substringScore(std::wstring_view original, const std::wstring& text, const std::wstring& word, size_t& where)
{
	int best = 0;
	const bool sameLength = original.size() == text.size();
	for (size_t pos = text.find(word); pos != std::wstring::npos; pos = text.find(word, pos + 1))
	{
		int s = kScoreInside;
		if (pos == 0)
			s = kScorePrefix;
		else if (sameLength ? isWordStart(original, pos) : !isAlnum(text[pos - 1]))
			s = (sameLength && isWordEnd(original, pos + word.size())) ? kScoreWholeWord : kScoreWordStart;
		if (s > best)
		{
			best = s;
			where = pos;
		}
		if (best == kScorePrefix)
			break;
	}
	return best;
}

// Grades a fuzzy alignment: all letters at word starts (initials) rank
// high, otherwise by how many are at word starts or follow each other.
int fuzzyScore(std::wstring_view text, const std::vector<int>& hits)
{
	const size_t m = hits.size();
	size_t starts = 0;
	size_t runs = 0;
	for (size_t k = 0; k < m; ++k)
	{
		const auto pos = static_cast<size_t>(hits[k]);
		if (isWordStart(text, pos))
			++starts;
		else if (k > 0 && hits[k] == hits[k - 1] + 1)
			++runs;
	}
	if (m >= 2 && starts == m)
	{
		// Initials. Do they come from words that follow each other?
		bool skipped = false;
		for (size_t k = 1; k < m && !skipped; ++k)
			for (auto pos = static_cast<size_t>(hits[k - 1]) + 1; pos < static_cast<size_t>(hits[k]); ++pos)
				if (isWordStart(text, pos) && isAlnum(text[pos]))
				{
					skipped = true;
					break;
				}
		return (hits[0] == 0 ? kScoreInitialsFirst : kScoreInitials) + (skipped ? 0 : kScoreNoSkipBonus);
	}
	const size_t good = starts + runs; // at least 1: the first letter is at a word start
	const int span = kScoreFuzzyMax - kScoreFuzzyMin;
	const int graded = kScoreFuzzyMin + static_cast<int>((good - 1) * static_cast<size_t>(span) / std::max<size_t>(1, m - 1));
	return std::clamp(graded, kScoreFuzzyMin, kScoreFuzzyMax);
}

void addRange(std::vector<int>& hits, size_t from, size_t count)
{
	for (size_t i = 0; i < count; ++i)
		hits.push_back(static_cast<int>(from + i));
}

void normalize(std::vector<int>& hits)
{
	std::sort(hits.begin(), hits.end());
	hits.erase(std::unique(hits.begin(), hits.end()), hits.end());
}

} // namespace

int fuzzyMatch(std::wstring_view text, std::wstring_view foldedText, std::wstring_view word, std::vector<int>& hits)
{
	const size_t m = word.size();
	const size_t n = std::min({ foldedText.size(), text.size(), kMaxFuzzyText });
	if (m == 0)
		return 0;
	if (m > n || m > kMaxFuzzyWord)
		return -1;

	constexpr int kNone = INT_MIN / 2;
	// score[j * n + i]: best score with word[j] matched at text[i];
	// from[j * n + i]: where word[j - 1] was matched for that score.
	std::vector<int> score(m * n, kNone);
	std::vector<int> from(m * n, -1);

	for (size_t i = 0; i < n; ++i)
		if (foldedText[i] == word[0] && isWordStart(text, i))
			score[i] = kCharScore + kBoundaryBonus + (i == 0 ? kStartBonus : 0);

	for (size_t j = 1; j < m; ++j)
	{
		const int* prev = &score[(j - 1) * n];
		int* cur = &score[j * n];
		int* curFrom = &from[j * n];
		// Best earlier match that leaves a gap (k < i - 1), kept while i moves on.
		int gapBest = kNone;
		int gapFrom = -1;
		for (size_t i = j; i < n; ++i)
		{
			if (i >= 2 && prev[i - 2] > gapBest)
			{
				gapBest = prev[i - 2];
				gapFrom = static_cast<int>(i - 2);
			}
			if (foldedText[i] != word[j])
				continue;
			int best = kNone;
			int bestFrom = -1;
			if (prev[i - 1] > kNone)
			{
				best = prev[i - 1] + kConsecutiveBonus;
				bestFrom = static_cast<int>(i - 1);
			}
			if (gapBest > kNone && gapBest - kGapPenalty > best)
			{
				best = gapBest - kGapPenalty;
				bestFrom = gapFrom;
			}
			if (bestFrom < 0)
				continue;
			cur[i] = best + kCharScore + (isWordStart(text, i) ? kBoundaryBonus : 0);
			curFrom[i] = bestFrom;
		}
	}

	const int* last = &score[(m - 1) * n];
	int best = kNone;
	int at = -1;
	for (size_t i = 0; i < n; ++i)
		if (last[i] > best)
		{
			best = last[i];
			at = static_cast<int>(i);
		}
	if (at < 0)
		return -1;

	std::vector<int> found(m);
	for (size_t j = m; j-- > 0;)
	{
		found[j] = at;
		at = from[j * n + static_cast<size_t>(at)];
	}
	hits.insert(hits.end(), found.begin(), found.end());
	return best;
}

Matcher::Matcher(std::wstring_view query)
{
	_whole = foldCase(query);
	std::wstring word;
	for (wchar_t c : _whole)
	{
		if (std::iswspace(static_cast<std::wint_t>(c)))
		{
			if (!word.empty())
				_words.push_back(std::move(word));
			word.clear();
		}
		else
			word.push_back(c);
	}
	if (!word.empty())
		_words.push_back(std::move(word));
	// the whole query without the surrounding spaces
	const size_t a = _whole.find_first_not_of(L" \t");
	const size_t b = _whole.find_last_not_of(L" \t");
	_whole = a == std::wstring::npos ? std::wstring() : _whole.substr(a, b - a + 1);
}

size_t Matcher::letters() const noexcept
{
	size_t n = 0;
	for (const auto& w : _words)
		n += w.size();
	return n;
}

MatchResult Matcher::match(std::wstring_view text, std::wstring_view detail) const
{
	MatchResult r;
	if (_words.empty())
	{
		r.score = 0;
		return r;
	}
	const std::wstring t = foldCase(text);
	const std::wstring d = foldCase(detail);
	// Hits are indices into the original strings; folding keeps the length
	// for practically all text, but do not highlight if it did not.
	const bool textHits = t.size() == text.size();
	const bool detailHits = d.size() == detail.size();

	int total = 0;
	for (const auto& w : _words)
	{
		// The better of a plain occurrence and a fuzzy one (initials).
		size_t where = 0;
		const int plain = substringScore(text, t, w, where);
		std::vector<int> fuzzyHits;
		int fuzzy = 0;
		if (w.size() >= 2 && textHits && fuzzyMatch(text, t, w, fuzzyHits) >= 0)
			fuzzy = fuzzyScore(text, fuzzyHits);
		if (plain > 0 || fuzzy > 0)
		{
			if (plain >= fuzzy)
			{
				total += plain;
				if (textHits)
					addRange(r.textHits, where, w.size());
			}
			else
			{
				total += fuzzy;
				r.textHits.insert(r.textHits.end(), fuzzyHits.begin(), fuzzyHits.end());
			}
			continue;
		}
		const size_t pos = d.find(w);
		if (pos != std::wstring::npos)
		{
			total += kScoreDetail;
			if (detailHits)
				addRange(r.detailHits, pos, w.size());
			continue;
		}
		r.textHits.clear();
		r.detailHits.clear();
		return r; // score stays -1
	}
	if (_words.size() > 1 && t.find(_whole) != std::wstring::npos)
		total += 25; // the words in this order, together
	if (t == _whole)
		total += 50; // exact name
	else if (t.rfind(_whole, 0) == 0)
		total += 20; // name starts with the query
	// Equal matches: the shorter name first ("Open File" before "Open
	// Folder as Workspace…"). Small enough not to change the order of
	// different kinds of matches.
	total -= std::min<int>(9, static_cast<int>(text.size() / 8));
	r.score = std::max(total, 1);
	normalize(r.textHits);
	normalize(r.detailHits);
	return r;
}

} // namespace dp::palette
