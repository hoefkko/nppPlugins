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
//
// The same groups give each of those documents a folder hint: the shortest
// end of its folder that no other document of the group shares
// ("server\conf" against "client\conf"). The panel shows the hint after the
// file name; the counter names remain for other plugins (interop).

#pragma once

#include "Types.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace dp {

class NameDisambiguator
{
public:
	// Registers a document. `folder` is its folder without the file name;
	// `openSeq` orders documents within a group.
	// Returns the IDs whose display name or folder hint may have changed.
	std::vector<DocId> add(DocId id, const std::wstring& fileName, const std::wstring& folder, std::uint64_t openSeq);

	// Unregisters a document. Returns the IDs whose display name or folder hint may have changed.
	std::vector<DocId> remove(DocId id);

	bool contains(DocId id) const { return _byDoc.count(id) != 0; }

	// The display name of a registered document.
	std::wstring displayName(DocId id) const;

	// What tells a document apart from the others with its file name: the last
	// folders of its path, as few as needed. Empty when the name is not shared.
	std::wstring folderHint(DocId id) const;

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
		std::vector<std::wstring> folders;       // the folder's parts, drive first
		std::vector<std::wstring> foldedFolders; // the same, case-folded
	};

	std::unordered_map<std::wstring, Group> _groups;
	std::unordered_map<DocId, DocInfo> _byDoc;
};

} // namespace dp
