// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "DocumentList.h"

namespace dp {

void DocumentList::setSortOptions(const SortOptions& options)
{
	if (options != _options)
	{
		_options = options;
		_dirty = true;
	}
}

void DocumentList::setFilterText(const std::wstring& text)
{
	if (text != _filter.text())
	{
		_filter.setText(text);
		_dirty = true;
	}
}

void DocumentList::rebuild()
{
	std::vector<const Document*> docs;
	docs.reserve(_model.size());
	for (const auto& d : _model.documents())
		if (_filter.matches(d->fileName, d->path))
			docs.push_back(d.get());
	sortDocuments(docs, _options);

	_rows.clear();
	_rows.reserve(docs.size());
	_rowOf.clear();
	_rowOf.reserve(docs.size());
	size_t untitled = 0;
	for (const auto* d : docs)
	{
		_rowOf[d->id] = static_cast<int>(_rows.size());
		_rows.push_back(d->id);
		if (d->untitled)
			++untitled;
	}
	// The untitled documents are the first rows then: the separator comes
	// right after them, unless one of the two groups is empty.
	const bool separate = _options.effectiveUntitledFirst() && untitled > 0 && untitled < docs.size();
	_separatorRow = separate ? static_cast<int>(untitled) : -1;
	_builtRevision = modelRevision();
	_dirty = false;
}

std::uint64_t DocumentList::modelRevision() const
{
	// Both only go up, so their sum changes when either does. Another sort order sets _dirty.
	return _model.revision() + (_options.order == SortOrder::LastEdit ? _model.editRevision() : 0);
}

bool DocumentList::rebuildIfNeeded()
{
	if (!_dirty && _builtRevision == modelRevision())
		return false;
	rebuild();
	return true;
}

int DocumentList::rowOf(DocId id) const
{
	auto it = _rowOf.find(id);
	return it == _rowOf.end() ? -1 : it->second;
}

DocId DocumentList::displayAt(size_t displayRow) const
{
	if (_separatorRow < 0)
		return at(displayRow);
	const auto separator = static_cast<size_t>(_separatorRow);
	if (displayRow == separator)
		return kNoDoc;
	return at(displayRow > separator ? displayRow - 1 : displayRow);
}

int DocumentList::displayRowOf(DocId id) const
{
	const int row = rowOf(id);
	return _separatorRow >= 0 && row >= _separatorRow ? row + 1 : row;
}

DocId DocumentList::neighbour(DocId active, bool forward) const
{
	if (_rows.empty())
		return kNoDoc;
	const int n = static_cast<int>(_rows.size());
	const int row = rowOf(active);
	if (row < 0)
		return forward ? _rows.front() : _rows.back();
	const int target = forward ? (row + 1) % n : (row - 1 + n) % n;
	return _rows[static_cast<size_t>(target)];
}

} // namespace dp
