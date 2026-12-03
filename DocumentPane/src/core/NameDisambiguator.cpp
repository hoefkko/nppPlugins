// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "NameDisambiguator.h"
#include "StringUtil.h"

#include <algorithm>

namespace dp {

std::vector<DocId> NameDisambiguator::add(DocId id, const std::wstring& fileName, std::uint64_t openSeq)
{
	std::vector<DocId> affected;
	if (_byDoc.count(id))
	{
		affected = remove(id);
	}

	std::wstring key = foldCase(fileName);
	_byDoc[id] = DocInfo{ key, fileName };
	Group& g = _groups[key];
	const auto pos = std::upper_bound(g.members.begin(), g.members.end(), openSeq,
	                                  [](std::uint64_t s, const Entry& e) { return s < e.seq; });
	g.members.insert(pos, Entry{ id, openSeq });
	for (const auto& e : g.members)
		affected.push_back(e.id);
	return affected;
}

std::vector<DocId> NameDisambiguator::remove(DocId id)
{
	std::vector<DocId> affected;
	auto it = _byDoc.find(id);
	if (it == _byDoc.end())
		return affected;
	auto git = _groups.find(it->second.key);
	_byDoc.erase(it);
	if (git == _groups.end())
		return affected;
	auto& members = git->second.members;
	members.erase(std::remove_if(members.begin(), members.end(), [id](const Entry& e) { return e.id == id; }),
	              members.end());
	if (members.empty())
	{
		_groups.erase(git);
		return affected;
	}
	for (const auto& e : members)
		affected.push_back(e.id);
	return affected;
}

std::wstring NameDisambiguator::displayName(DocId id) const
{
	auto it = _byDoc.find(id);
	if (it == _byDoc.end())
		return std::wstring();
	auto git = _groups.find(it->second.key);
	if (git == _groups.end())
		return it->second.fileName;
	const auto& members = git->second.members;
	size_t index = 0;
	for (; index < members.size(); ++index)
		if (members[index].id == id)
			break;
	if (index == 0 || index >= members.size())
		return it->second.fileName;
	return it->second.fileName + L" (" + std::to_wstring(index + 1) + L")";
}

void NameDisambiguator::clear()
{
	_groups.clear();
	_byDoc.clear();
}

} // namespace dp
