// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// DocumentList: the flat, sorted and filtered view of the model that the list
// control shows, plus Previous/Next navigation over its visible rows. It is
// UI-free so that it works while the panel is hidden and can be unit-tested.
// A future tree mode would be a second view over the same model.

#pragma once

#include "DocumentFilter.h"
#include "DocumentModel.h"
#include "DocumentSorter.h"

#include <unordered_map>
#include <vector>

namespace dp {

class DocumentList
{
public:
	explicit DocumentList(const DocumentModel& model) : _model(model) {}

	void setSortOptions(const SortOptions& options);
	const SortOptions& sortOptions() const noexcept { return _options; }

	void setFilterText(const std::wstring& text);
	const DocumentFilter& filter() const noexcept { return _filter; }

	// Recomputes the rows from the model. Cheap enough to call after every
	// model change (a memcmp sort of the cached collation keys).
	void rebuild();
	// Rebuilds only when the model, the options or the filter changed since the
	// last rebuild. Returns true when it rebuilt.
	bool rebuildIfNeeded();

	const std::vector<DocId>& rows() const noexcept { return _rows; }
	size_t size() const noexcept { return _rows.size(); }
	DocId at(size_t row) const { return row < _rows.size() ? _rows[row] : kNoDoc; }
	// Row of a document, or -1 when it is filtered out or unknown.
	int rowOf(DocId id) const;

	// ---- display rows ------------------------------------------------------
	// What the panel shows: the rows, plus a separator row between the untitled
	// documents and the saved ones when "Untitled Documents First" is in effect
	// and both groups have visible rows. The separator is not a document:
	// rows(), rowOf() and Previous/Next do not know it.
	size_t displayCount() const noexcept { return _rows.size() + (_separatorRow >= 0 ? 1 : 0); }
	// Display row of the separator, or -1 when there is none.
	int separatorDisplayRow() const noexcept { return _separatorRow; }
	// The document on a display row; kNoDoc for the separator and past the end.
	DocId displayAt(size_t displayRow) const;
	// Display row of a document, or -1 when it is filtered out or unknown.
	int displayRowOf(DocId id) const;

	// Previous/Next Document. Moves through the visible rows only and wraps
	// around. When `active` is not visible, Next starts at the top and
	// Previous at the bottom. Returns kNoDoc when nothing is visible.
	DocId previous(DocId active) const { return neighbour(active, false); }
	DocId next(DocId active) const { return neighbour(active, true); }

private:
	// Changes when the model changed in a way that matters for the current order.
	std::uint64_t modelRevision() const;

	DocId neighbour(DocId active, bool forward) const;

	const DocumentModel& _model;
	SortOptions _options;
	DocumentFilter _filter;
	std::vector<DocId> _rows;
	std::unordered_map<DocId, int> _rowOf;
	int _separatorRow = -1; // display row of the separator (= number of untitled rows), or -1
	std::uint64_t _builtRevision = ~0ull;
	bool _dirty = true;
};

} // namespace dp
