// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// ShadingHistory: which documents were viewed and edited recently, and the
// colours that show it in the list.
//
// Two histories of document IDs, most recent first, at most 10 entries each:
//   - view history: a document moves to the front when it becomes active;
//   - edit history: a document moves to the front when its text changes
//     (throttled to one update per document per 500 ms).
//
// The two are shown apart: the background tint of a row says how recently the
// document was viewed, a bar at the start of the row how recently it was
// edited. Both have three strengths, for places 1-3, 4-6 and 7-10.

#pragma once

#include "Color.h"
#include "Types.h"

#include <cstdint>
#include <deque>
#include <optional>
#include <unordered_map>
#include <vector>

namespace dp {

class ShadingHistory
{
public:
	static constexpr size_t kMaxEntries = 10;
	static constexpr std::uint64_t kEditThrottleMs = 500;

	// Returns true when the history changed.
	bool touchView(DocId id);
	bool touchEdit(DocId id, std::uint64_t nowMs);
	bool remove(DocId id);
	void clear();

	const std::deque<DocId>& viewHistory() const noexcept { return _view; }
	const std::deque<DocId>& editHistory() const noexcept { return _edit; }
	void setHistories(const std::vector<DocId>& view, const std::vector<DocId>& edit);

	int viewRank(DocId id) const; // 1-based, 0 when absent
	int editRank(DocId id) const;
	bool empty() const noexcept { return _view.empty() && _edit.empty(); }

	// The background tint and the colour of the edit bar; nullopt when the
	// document is not in that history.
	std::optional<Color> viewTint(DocId id, Color listBackground, Color viewShade) const;
	std::optional<Color> editBar(DocId id, Color listBackground, Color barColor) const;

private:
	static bool moveToFront(std::deque<DocId>& history, DocId id);
	static int rankIn(const std::deque<DocId>& history, DocId id);

	std::deque<DocId> _view;
	std::deque<DocId> _edit;
	std::unordered_map<DocId, std::uint64_t> _lastEditMs;
};

} // namespace dp
