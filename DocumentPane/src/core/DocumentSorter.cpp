// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "DocumentSorter.h"

#include <algorithm>

namespace dp {

bool documentLess(const Document& a, const Document& b, const SortOptions& options)
{
	if (options.effectiveUntitledFirst() && a.untitled != b.untitled)
		return a.untitled; // untitled group first

	int c = 0;
	switch (options.order)
	{
		case SortOrder::DocumentName:
			c = a.nameKey.compare(b.nameKey);
			break;
		case SortOrder::DocumentPath:
			// For untitled documents `path` is their name, so they compare by name.
			c = a.pathKey.compare(b.pathKey);
			break;
		case SortOrder::OpeningOrder:
			break;
		case SortOrder::CustomSorting:
			if (a.customRank != b.customRank)
				return a.customRank < b.customRank;
			break;
		case SortOrder::LastEdit:
			if (a.lastEditKey() != b.lastEditKey())
				return a.lastEditKey() < b.lastEditKey();
			break;
		case SortOrder::TabOrder:
			if (a.tabRank != b.tabRank)
				return a.tabRank < b.tabRank;
			break;
	}
	if (c != 0)
		return c < 0;
	return a.openSeq < b.openSeq;
}

void sortDocuments(std::vector<const Document*>& docs, const SortOptions& options)
{
	std::sort(docs.begin(), docs.end(),
	          [&options](const Document* a, const Document* b) { return documentLess(*a, *b, options); });
}

std::vector<DocId> sortedDocuments(const DocumentModel& model, const SortOptions& options)
{
	std::vector<const Document*> v;
	v.reserve(model.size());
	for (const auto& d : model.documents())
		v.push_back(d.get());
	sortDocuments(v, options);
	std::vector<DocId> out;
	out.reserve(v.size());
	for (const auto* d : v)
		out.push_back(d->id);
	return out;
}

const wchar_t* sortOrderKey(SortOrder order)
{
	switch (order)
	{
		case SortOrder::DocumentName: return L"name";
		case SortOrder::DocumentPath: return L"path";
		case SortOrder::OpeningOrder: return L"opening";
		case SortOrder::CustomSorting: return L"custom";
		case SortOrder::LastEdit: return L"lastedit";
		case SortOrder::TabOrder: return L"tab";
	}
	return L"name";
}

SortOrder sortOrderFromKey(const std::wstring& key, SortOrder fallback)
{
	for (SortOrder o : { SortOrder::DocumentName, SortOrder::DocumentPath, SortOrder::OpeningOrder, SortOrder::CustomSorting,
	                    SortOrder::LastEdit, SortOrder::TabOrder })
		if (key == sortOrderKey(o))
			return o;
	return fallback;
}

} // namespace dp
