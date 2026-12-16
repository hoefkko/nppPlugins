// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// DocumentModel: the open documents, as reported by Notepad++. One entry per
// buffer ID, so a document that is open in both views appears once. No Win32
// UI code: the plugin feeds it from Notepad++ notifications and the panel only
// reads from it.
//
// The model stores the full path and the folder of each document, so that a
// future tree mode can group the same model by folder.

#pragma once

#include "Collator.h"
#include "NameDisambiguator.h"
#include "Types.h"

#include <cstdint>
#include <limits>
#include <deque>
#include <memory>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace dp {

// Tab position of a document whose tab has not been read yet: it sorts last.
inline constexpr std::int64_t kNoTabRank = std::numeric_limits<std::int64_t>::max();

// A point in time as a Windows FILETIME: 100 ns units since 1601, UTC. 0 = unknown.
using FileTime = std::uint64_t;
inline constexpr FileTime kFileTimePerMs = 10'000;

struct Document
{
	DocId id = kNoDoc;
	std::wstring path;        // full path; for an untitled document its Notepad++ name ("new 1")
	std::wstring fileName;    // name without folder
	std::wstring folder;      // folder without trailing separator; empty when untitled
	std::wstring displayName; // fileName plus " (2)" etc. when needed (sorting, other plugins)
	std::wstring folderHint;  // what tells it apart when the file name is shared: "server\conf"; else empty

	bool untitled = false;      // a new document that was never saved
	bool modified = false;      // unsaved changes
	bool readOnly = false;      // read-only in Notepad++ (user or file attribute)
	bool deletedOnDisk = false; // the file no longer exists
	bool changedOnDisk = false; // the file was modified by another program
	bool loadFailed = false;    // Notepad++ could not load the file

	std::uint64_t openSeq = 0;  // opening order in this session
	std::int64_t customRank = 0; // position in the user's custom order
	std::int64_t tabRank = kNoTabRank; // position on Notepad++'s tab bars (see setTabOrder)

	FileTime created = 0;   // the file's creation time
	FileTime lastWrite = 0; // the file's last write time
	FileTime editTime = 0;  // last text change in Notepad++ (see lastEdit)
	int editRank = 0;       // 1-based place in the edit history, 0 when absent (see setEditOrder)

	std::string nameKey; // collation key of displayName
	std::string pathKey; // collation key of path

	// Dimmed in the list: the file is gone or could not be loaded.
	bool isUnavailable() const noexcept { return !untitled && (deletedOnDisk || loadFailed); }

	// When the text was last changed: with unsaved changes the last change in
	// Notepad++, otherwise what the file says. So undoing or discarding the
	// changes brings the file's own time back.
	FileTime lastEdit() const noexcept { return modified && editTime > lastWrite ? editTime : lastWrite; }

	// The order of Last Edit, smallest first: the documents in the edit history
	// (those with an edit bar) as they were edited, then the others with unsaved
	// changes, then the rest; in the last two groups the latest lastEdit() first.
	// So files that only other programs write stay below the user's own edits.
	using LastEditKey = std::tuple<int, int, FileTime>;
	LastEditKey lastEditKey() const noexcept
	{
		if (editRank > 0)
			return { 0, editRank, 0 };
		return { modified ? 1 : 2, 0, ~lastEdit() };
	}
};

class DocumentModel
{
public:
	explicit DocumentModel(const Collator& collator) : _collator(collator) {}
	DocumentModel(const DocumentModel&) = delete;
	DocumentModel& operator=(const DocumentModel&) = delete;

	// ---- queries ---------------------------------------------------------
	size_t size() const noexcept { return _docs.size(); }
	bool empty() const noexcept { return _docs.empty(); }
	bool contains(DocId id) const { return _index.count(id) != 0; }
	const Document* find(DocId id) const;
	const std::vector<std::unique_ptr<Document>>& documents() const noexcept { return _docs; }

	// Finds a document by its persistence key (full path, or name when untitled),
	// ignoring case.
	DocId findByKey(const std::wstring& key) const;
	static std::wstring keyOf(const Document& d) { return d.path; }

	// Incremented whenever something that affects sorting or filtering changes
	// (documents added/removed, names, paths, custom order, tab order).
	std::uint64_t revision() const noexcept { return _revision; }
	// Incremented whenever the order of the last edits changes. Separate, so that
	// editing does not rebuild a list that is sorted in another way.
	std::uint64_t editRevision() const noexcept { return _editRevision; }

	// ---- updates -----------------------------------------------------------
	// Adds a document. Returns false when it was already known (its path is
	// updated in that case).
	bool add(DocId id, const std::wstring& path);
	bool remove(DocId id);
	// Rename / save-as. Returns true when the path changed.
	bool setPath(DocId id, const std::wstring& path);

	bool setModified(DocId id, bool v);
	bool setReadOnly(DocId id, bool v) { return setFlag(id, &Document::readOnly, v); }
	bool setDeletedOnDisk(DocId id, bool v) { return setFlag(id, &Document::deletedOnDisk, v); }
	bool setChangedOnDisk(DocId id, bool v) { return setFlag(id, &Document::changedOnDisk, v); }
	bool setLoadFailed(DocId id, bool v) { return setFlag(id, &Document::loadFailed, v); }

	// ---- last edit ---------------------------------------------------------
	// A document's editTime is updated at most this often: one command can
	// change the text thousands of times.
	static constexpr FileTime kEditTimeThrottle = 500 * kFileTimePerMs;

	// The text was changed in Notepad++. Returns true when the document's place
	// in the order of last edits changed.
	bool noteEdit(DocId id, FileTime now);
	// The edit history, most recently edited first. Returns true when a
	// document's place in it changed.
	bool setEditOrder(const std::deque<DocId>& order);
	// The times of the file. Returns true when one of them changed.
	bool setFileTimes(DocId id, FileTime created, FileTime lastWrite);

	void clear();

	// ---- tab order ---------------------------------------------------------
	// Records the order of the documents on the tab bars: `order` lists them
	// as the tabs show them. Documents that are not listed keep their place
	// after the listed ones (a new document, until its tab position is read).
	// Returns true when a position changed.
	bool setTabOrder(const std::vector<DocId>& order);

	// ---- custom order ------------------------------------------------------
	// All documents in custom order.
	std::vector<DocId> customOrder() const;
	// Moves `moved` right before `before` (kNoDoc = to the end).
	bool moveBefore(DocId moved, DocId before);
	// Applies a saved order (list of keys). Known documents take the saved
	// positions; the others follow in their current custom order.
	void applyCustomOrderKeys(const std::vector<std::wstring>& keys);
	std::vector<std::wstring> customOrderKeys() const;

private:
	Document* findMutable(DocId id);
	bool setFlag(DocId id, bool Document::*flag, bool v);
	// After a change of d.lastEditKey(): a new edit revision when the order changed.
	bool lastEditChanged(const Document& d, const Document::LastEditKey& before);
	void applyPath(Document& d, const std::wstring& path);
	void refreshDisplayNames(const std::vector<DocId>& ids);
	void renumberCustomRanks(const std::vector<DocId>& order);

	const Collator& _collator;
	std::vector<std::unique_ptr<Document>> _docs;
	std::unordered_map<DocId, size_t> _index;
	NameDisambiguator _names;
	std::uint64_t _nextSeq = 1;
	std::int64_t _nextRank = 0;
	std::uint64_t _revision = 0;
	std::uint64_t _editRevision = 0;
};

} // namespace dp
