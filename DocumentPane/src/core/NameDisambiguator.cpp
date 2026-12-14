// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "NameDisambiguator.h"
#include "StringUtil.h"

#include <algorithm>

namespace dp {

namespace {

std::vector<std::wstring> splitFolder(const std::wstring& folder)
{
	std::vector<std::wstring> parts;
	size_t start = 0;
	for (size_t i = 0; i <= folder.size(); ++i)
	{
		if (i == folder.size() || folder[i] == L'\\' || folder[i] == L'/')
		{
			if (i > start)
				parts.push_back(folder.substr(start, i - start));
			start = i + 1;
		}
	}
	return parts;
}

// True when the last `count` parts of both folders are the same. A folder
// with fewer parts only equals a folder with exactly the same parts.
bool sameTail(const std::vector<std::wstring>& a, const std::vector<std::wstring>& b, size_t count)
{
	const size_t na = std::min(count, a.size());
	const size_t nb = std::min(count, b.size());
	if (na != nb)
		return false;
	return std::equal(a.end() - static_cast<std::ptrdiff_t>(na), a.end(), b.end() - static_cast<std::ptrdiff_t>(nb));
}

} // namespace

std::vector<DocId> NameDisambiguator::add(DocId id, const std::wstring& fileName, const std::wstring& folder,
                                          std::uint64_t openSeq)
{
	std::vector<DocId> affected;
	if (_byDoc.count(id))
	{
		affected = remove(id);
	}

	std::wstring key = foldCase(fileName);
	DocInfo info{ key, fileName, splitFolder(folder), {} };
	for (const auto& part : info.folders)
		info.foldedFolders.push_back(foldCase(part));
	_byDoc[id] = std::move(info);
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

std::wstring NameDisambiguator::folderHint(DocId id) const
{
	auto it = _byDoc.find(id);
	if (it == _byDoc.end())
		return std::wstring();
	auto git = _groups.find(it->second.key);
	if (git == _groups.end() || git->second.members.size() < 2)
		return std::wstring();

	const DocInfo& self = it->second;
	size_t count = 1;
	for (; count < self.folders.size(); ++count)
	{
		bool unique = true;
		for (const auto& e : git->second.members)
		{
			if (e.id == id)
				continue;
			auto other = _byDoc.find(e.id);
			if (other != _byDoc.end() && sameTail(self.foldedFolders, other->second.foldedFolders, count))
			{
				unique = false;
				break;
			}
		}
		if (unique)
			break;
	}
	// `count` parts from the end; the whole folder when nothing shorter is unique.
	std::wstring hint;
	for (size_t i = self.folders.size() - std::min(count, self.folders.size()); i < self.folders.size(); ++i)
	{
		if (!hint.empty())
			hint += L'\\';
		hint += self.folders[i];
	}
	return hint;
}

void NameDisambiguator::clear()
{
	_groups.clear();
	_byDoc.clear();
}

} // namespace dp
