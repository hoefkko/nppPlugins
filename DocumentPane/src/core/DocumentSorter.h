// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// DocumentSorter: the sort orders, "Untitled Documents First" and the custom
// order. Pure functions over the model.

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
};

struct SortOptions
{
	SortOrder order = SortOrder::DocumentName;
	bool untitledFirst = false;

	// "Untitled Documents First" does not apply to Custom Sorting, where the
	// user decides the order.
	bool effectiveUntitledFirst() const noexcept { return untitledFirst && order != SortOrder::CustomSorting; }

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

// Names used in the settings file.
const wchar_t* sortOrderKey(SortOrder order);
SortOrder sortOrderFromKey(const std::wstring& key, SortOrder fallback = SortOrder::DocumentName);

} // namespace dp
