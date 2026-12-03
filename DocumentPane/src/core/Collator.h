// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// String ordering for the "Document Name" and "Document Path" sort orders:
// case-insensitive, locale-aware, with natural number order (file2 < file10).
//
// The collator produces *sort keys*: byte strings whose plain byte-wise order
// equals the string order. The model computes a key once per name/path, so
// sorting 2,000 documents is a memcmp sort instead of 2,000 * log2(2,000)
// locale-aware comparisons.

#pragma once

#include <memory>
#include <string>
#include <string_view>

namespace dp {

class Collator
{
public:
	virtual ~Collator() = default;
	virtual std::string sortKey(std::wstring_view s) const = 0;

	// Convenience: <0, 0, >0 like CompareStringEx - 2.
	int compare(std::wstring_view a, std::wstring_view b) const;
};

// Portable implementation: case folding plus natural number order. Used on
// non-Windows builds (unit tests) and as a fallback when LCMapStringEx fails.
class PortableNaturalCollator final : public Collator
{
public:
	std::string sortKey(std::wstring_view s) const override;
};

#ifdef _WIN32
// Windows implementation: LCMapStringEx(LCMAP_SORTKEY) with
// LINGUISTIC_IGNORECASE | SORT_DIGITSASNUMBERS for the user's locale. Sort keys
// order strings exactly like CompareStringEx with the same flags.
class WindowsCollator final : public Collator
{
public:
	std::string sortKey(std::wstring_view s) const override;
};
#endif

// The collator to use on this platform.
std::unique_ptr<Collator> makeDefaultCollator();

} // namespace dp
