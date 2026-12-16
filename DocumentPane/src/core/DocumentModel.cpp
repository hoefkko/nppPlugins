// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "DocumentModel.h"
#include "StringUtil.h"

#include <algorithm>

namespace dp {

const Document* DocumentModel::find(DocId id) const
{
	auto it = _index.find(id);
	return it == _index.end() ? nullptr : _docs[it->second].get();
}

Document* DocumentModel::findMutable(DocId id)
{
	auto it = _index.find(id);
	return it == _index.end() ? nullptr : _docs[it->second].get();
}

DocId DocumentModel::findByKey(const std::wstring& key) const
{
	const std::wstring folded = foldCase(key);
	for (const auto& d : _docs)
		if (foldCase(d->path) == folded)
			return d->id;
	return kNoDoc;
}

void DocumentModel::applyPath(Document& d, const std::wstring& path)
{
	d.path = path;
	d.untitled = isUntitledPath(path);
	d.fileName = std::wstring(fileNameOf(path));
	d.folder = d.untitled ? std::wstring() : std::wstring(folderOf(path));
	d.pathKey = _collator.sortKey(d.path);
}

void DocumentModel::refreshDisplayNames(const std::vector<DocId>& ids)
{
	for (DocId id : ids)
	{
		Document* d = findMutable(id);
		if (!d)
			continue;
		std::wstring name = d->untitled ? d->fileName : _names.displayName(id);
		if (name != d->displayName || d->nameKey.empty())
		{
			d->displayName = std::move(name);
			d->nameKey = _collator.sortKey(d->displayName);
		}
		d->folderHint = d->untitled ? std::wstring() : _names.folderHint(id);
	}
}

bool DocumentModel::add(DocId id, const std::wstring& path)
{
	if (contains(id))
	{
		setPath(id, path);
		return false;
	}
	auto doc = std::make_unique<Document>();
	doc->id = id;
	doc->openSeq = _nextSeq++;
	doc->customRank = _nextRank++;
	applyPath(*doc, path);
	_index[id] = _docs.size();
	_docs.push_back(std::move(doc));

	std::vector<DocId> affected{ id };
	const Document& d = *_docs.back();
	if (!d.untitled)
	{
		auto more = _names.add(id, d.fileName, d.folder, d.openSeq);
		affected.insert(affected.end(), more.begin(), more.end());
	}
	refreshDisplayNames(affected);
	++_revision;
	return true;
}

bool DocumentModel::remove(DocId id)
{
	auto it = _index.find(id);
	if (it == _index.end())
		return false;
	const size_t pos = it->second;
	_index.erase(it);
	if (pos != _docs.size() - 1)
	{
		std::swap(_docs[pos], _docs.back());
		_index[_docs[pos]->id] = pos;
	}
	_docs.pop_back();
	refreshDisplayNames(_names.remove(id));
	++_revision;
	return true;
}

bool DocumentModel::setPath(DocId id, const std::wstring& path)
{
	Document* d = findMutable(id);
	if (!d || d->path == path)
		return false;
	std::vector<DocId> affected = _names.remove(id);
	applyPath(*d, path);
	if (!d->untitled)
	{
		auto more = _names.add(id, d->fileName, d->folder, d->openSeq);
		affected.insert(affected.end(), more.begin(), more.end());
	}
	affected.push_back(id);
	refreshDisplayNames(affected);
	++_revision;
	return true;
}

bool DocumentModel::setFlag(DocId id, bool Document::*flag, bool v)
{
	Document* d = findMutable(id);
	if (!d || d->*flag == v)
		return false;
	d->*flag = v;
	return true;
}

bool DocumentModel::lastEditChanged(const Document& d, const Document::LastEditKey& before)
{
	const auto now = d.lastEditKey();
	if (now == before)
		return false;
	const auto low = std::min(now, before);
	const auto high = std::max(now, before);
	for (const auto& other : _docs)
	{
		if (other.get() == &d)
			continue;
		const auto key = other->lastEditKey();
		if (key >= low && key <= high)
		{
			++_editRevision;
			return true;
		}
	}
	return false;
}

bool DocumentModel::setModified(DocId id, bool v)
{
	Document* d = findMutable(id);
	if (!d || d->modified == v)
		return false;
	const auto before = d->lastEditKey();
	d->modified = v;
	lastEditChanged(*d, before);
	return true;
}

bool DocumentModel::noteEdit(DocId id, FileTime now)
{
	Document* d = findMutable(id);
	if (!d || (now >= d->editTime && now - d->editTime < kEditTimeThrottle))
		return false;
	const auto before = d->lastEditKey();
	d->editTime = now;
	return lastEditChanged(*d, before);
}

bool DocumentModel::setEditOrder(const std::deque<DocId>& order)
{
	bool changed = false;
	for (const auto& d : _docs)
	{
		const auto it = std::find(order.begin(), order.end(), d->id);
		const int rank = it == order.end() ? 0 : static_cast<int>(it - order.begin()) + 1;
		if (d->editRank != rank)
		{
			d->editRank = rank;
			changed = true;
		}
	}
	if (changed)
		++_editRevision;
	return changed;
}

bool DocumentModel::setFileTimes(DocId id, FileTime created, FileTime lastWrite)
{
	Document* d = findMutable(id);
	if (!d || (d->created == created && d->lastWrite == lastWrite))
		return false;
	const auto before = d->lastEditKey();
	d->created = created;
	d->lastWrite = lastWrite;
	lastEditChanged(*d, before);
	return true;
}

void DocumentModel::clear()
{
	_docs.clear();
	_index.clear();
	_names.clear();
	++_revision;
}

bool DocumentModel::setTabOrder(const std::vector<DocId>& order)
{
	bool changed = false;
	std::int64_t rank = 0;
	for (DocId id : order)
	{
		Document* d = findMutable(id);
		if (!d)
			continue;
		if (d->tabRank != rank)
		{
			d->tabRank = rank;
			changed = true;
		}
		++rank;
	}
	if (changed)
		++_revision;
	return changed;
}

std::vector<DocId> DocumentModel::customOrder() const
{
	std::vector<const Document*> v;
	v.reserve(_docs.size());
	for (const auto& d : _docs)
		v.push_back(d.get());
	std::sort(v.begin(), v.end(), [](const Document* a, const Document* b) {
		if (a->customRank != b->customRank)
			return a->customRank < b->customRank;
		return a->openSeq < b->openSeq;
	});
	std::vector<DocId> out;
	out.reserve(v.size());
	for (const auto* d : v)
		out.push_back(d->id);
	return out;
}

void DocumentModel::renumberCustomRanks(const std::vector<DocId>& order)
{
	std::int64_t rank = 0;
	for (DocId id : order)
		if (Document* d = findMutable(id))
			d->customRank = rank++;
	_nextRank = rank;
	++_revision;
}

bool DocumentModel::moveBefore(DocId moved, DocId before)
{
	if (!contains(moved) || moved == before)
		return false;
	std::vector<DocId> order = customOrder();
	order.erase(std::remove(order.begin(), order.end(), moved), order.end());
	auto pos = before == kNoDoc ? order.end() : std::find(order.begin(), order.end(), before);
	order.insert(pos, moved);
	const std::vector<DocId> old = customOrder();
	if (old == order)
		return false;
	renumberCustomRanks(order);
	return true;
}

void DocumentModel::applyCustomOrderKeys(const std::vector<std::wstring>& keys)
{
	std::unordered_map<std::wstring, DocId> byKey;
	for (const auto& d : _docs)
		byKey.emplace(foldCase(d->path), d->id);

	std::vector<DocId> order;
	std::unordered_map<DocId, bool> placed;
	for (const auto& k : keys)
	{
		auto it = byKey.find(foldCase(k));
		if (it != byKey.end() && !placed[it->second])
		{
			order.push_back(it->second);
			placed[it->second] = true;
		}
	}
	for (DocId id : customOrder())
		if (!placed[id])
			order.push_back(id);
	renumberCustomRanks(order);
}

std::vector<std::wstring> DocumentModel::customOrderKeys() const
{
	std::vector<std::wstring> keys;
	for (DocId id : customOrder())
		if (const Document* d = find(id))
			keys.push_back(keyOf(*d));
	return keys;
}

} // namespace dp
