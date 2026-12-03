// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Kate-style display names for documents that share a file name:
// "server.log", "server.log (2)", "server.log (3)". The document opened first
// keeps the plain name. File names are compared case-insensitively (Windows
// file names are case-insensitive). When a group shrinks to one document, its
// counter disappears; when a document in the middle closes, the later ones
// move up ("(3)" becomes "(2)").

#pragma once

#include "Types.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace dp {

class NameDisambiguator
{
public:
	// Registers a document. `openSeq` orders documents within a group.
	// Returns the IDs whose display name may have changed.
	std::vector<DocId> add(DocId id, const std::wstring& fileName, std::uint64_t openSeq);

	// Unregisters a document. Returns the IDs whose display name may have changed.
	std::vector<DocId> remove(DocId id);

	bool contains(DocId id) const { return _byDoc.count(id) != 0; }

	// The display name of a registered document.
	std::wstring displayName(DocId id) const;

	void clear();

private:
	struct Entry
	{
		DocId id;
		std::uint64_t seq;
	};
	struct Group
	{
		std::vector<Entry> members; // sorted by seq
	};
	struct DocInfo
	{
		std::wstring key; // folded file name
		std::wstring fileName; // the document's own spelling
	};

	std::unordered_map<std::wstring, Group> _groups;
	std::unordered_map<DocId, DocInfo> _byDoc;
};

} // namespace dp
