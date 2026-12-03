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
		if (_filter.matches(d->displayName))
			docs.push_back(d.get());
	sortDocuments(docs, _options);

	_rows.clear();
	_rows.reserve(docs.size());
	_rowOf.clear();
	_rowOf.reserve(docs.size());
	for (const auto* d : docs)
	{
		_rowOf[d->id] = static_cast<int>(_rows.size());
		_rows.push_back(d->id);
	}
	_builtRevision = _model.revision();
	_dirty = false;
}

bool DocumentList::rebuildIfNeeded()
{
	if (!_dirty && _builtRevision == _model.revision())
		return false;
	rebuild();
	return true;
}

int DocumentList::rowOf(DocId id) const
{
	auto it = _rowOf.find(id);
	return it == _rowOf.end() ? -1 : it->second;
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
