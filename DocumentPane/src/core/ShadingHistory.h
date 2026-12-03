// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// ShadingHistory: Kate's background shading of recently viewed and recently
// edited documents.
//
// Two histories of document IDs, most recent first, at most 10 entries each:
//   - view history: a document moves to the front when it becomes active;
//   - edit history: a document moves to the front when its text changes
//     (throttled to one update per document per 500 ms).
//
// For a document in at least one history (hc/ec = history sizes,
// viewRank/editRank = 1-based positions, 0 when absent):
//
//   shade = viewShade
//   if editRank > 0:
//       v = hc - viewRank
//       e = (ec - editRank + 1)^2
//       n = max(v + e, 1)
//       shade = (viewShade * v + editShade * e) / n      per channel, integer math
//   t = clamp((hc - viewRank + 1) / hc, 0, 1)            t = 1 when hc == 0
//   background = mix(listBackground, shade, t)           base + (shade - base) * t, rounded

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

	// The tinted background of a document, or nullopt when it is in neither
	// history (normal background).
	std::optional<Color> background(DocId id, Color listBackground, Color viewShade, Color editShade) const;

	// The formula itself, for unit tests.
	static Color computeBackground(int hc, int ec, int viewRank, int editRank,
	                               Color listBackground, Color viewShade, Color editShade);

private:
	static bool moveToFront(std::deque<DocId>& history, DocId id);
	static int rankIn(const std::deque<DocId>& history, DocId id);

	std::deque<DocId> _view;
	std::deque<DocId> _edit;
	std::unordered_map<DocId, std::uint64_t> _lastEditMs;
};

} // namespace dp
