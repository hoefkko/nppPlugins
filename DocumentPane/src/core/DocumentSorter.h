// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// DocumentSorter: the sort orders, "Untitled Documents First", the custom
// order and the tab order. Pure functions over the model.

#pragma once

#include "DocumentModel.h"

#include <string>
#include <vector>

namespace dp {

enum class SortOrder
{
	DocumentName,
	DocumentPath,
	OpeningOrder,
	CustomSorting,
	LastEdit, // most recently edited first (Document::lastEditKey)
	TabOrder, // as on Notepad++'s tab bars: main view, then the other view
};

struct SortOptions
{
	SortOrder order = SortOrder::DocumentName;
	bool untitledFirst = false;

	// "Untitled Documents First" does not apply to Custom Sorting and Tab
	// Order, where the user decides the order.
	bool appliesUntitledFirst() const noexcept
	{
		return order != SortOrder::CustomSorting && order != SortOrder::TabOrder;
	}
	bool effectiveUntitledFirst() const noexcept { return untitledFirst && appliesUntitledFirst(); }

	bool operator==(const SortOptions& o) const noexcept { return order == o.order && untitledFirst == o.untitledFirst; }
	bool operator!=(const SortOptions& o) const noexcept { return !(*this == o); }
};

// Strict weak ordering of two documents. Ties are broken by opening order, so
// the result is deterministic.
bool documentLess(const Document& a, const Document& b, const SortOptions& options);

// Sorts in place.
void sortDocuments(std::vector<const Document*>& docs, const SortOptions& options);

// Convenience: all documents of the model, sorted.
std::vector<DocId> sortedDocuments(const DocumentModel& model, const SortOptions& options);

// Tab Order, a row dragged to a new place: the tab index a tab has to end at.
// `from` is its index on its tab bar, `before` the index of the tab it is
// dropped in front of (`count`, or more, for the end of the bar). Taking
// the tab out first shifts the tabs behind it one place down.
constexpr int tabDropTarget(int from, int before, int count) noexcept
{
	if (count <= 0 || from < 0 || from >= count)
		return from;
	const int b = before < 0 ? 0 : (before > count ? count : before);
	return b > from ? b - 1 : b;
}

// Names used in the settings file.
const wchar_t* sortOrderKey(SortOrder order);
SortOrder sortOrderFromKey(const std::wstring& key, SortOrder fallback = SortOrder::DocumentName);

} // namespace dp
