// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ShadingHistory.h"

#include <algorithm>

namespace dp {

bool ShadingHistory::moveToFront(std::deque<DocId>& history, DocId id)
{
	if (!history.empty() && history.front() == id)
		return false;
	auto it = std::find(history.begin(), history.end(), id);
	if (it != history.end())
		history.erase(it);
	history.push_front(id);
	while (history.size() > kMaxEntries)
		history.pop_back();
	return true;
}

int ShadingHistory::rankIn(const std::deque<DocId>& history, DocId id)
{
	auto it = std::find(history.begin(), history.end(), id);
	return it == history.end() ? 0 : static_cast<int>(it - history.begin()) + 1;
}

bool ShadingHistory::touchView(DocId id)
{
	if (id == kNoDoc)
		return false;
	return moveToFront(_view, id);
}

bool ShadingHistory::touchEdit(DocId id, std::uint64_t nowMs)
{
	if (id == kNoDoc)
		return false;
	auto it = _lastEditMs.find(id);
	if (it != _lastEditMs.end() && nowMs >= it->second && nowMs - it->second < kEditThrottleMs)
		return false;
	_lastEditMs[id] = nowMs;
	return moveToFront(_edit, id);
}

bool ShadingHistory::remove(DocId id)
{
	bool changed = false;
	for (auto* h : { &_view, &_edit })
	{
		auto it = std::find(h->begin(), h->end(), id);
		if (it != h->end())
		{
			h->erase(it);
			changed = true;
		}
	}
	_lastEditMs.erase(id);
	return changed;
}

void ShadingHistory::clear()
{
	_view.clear();
	_edit.clear();
	_lastEditMs.clear();
}

void ShadingHistory::setHistories(const std::vector<DocId>& view, const std::vector<DocId>& edit)
{
	clear();
	for (DocId id : view)
		if (id != kNoDoc && std::find(_view.begin(), _view.end(), id) == _view.end() && _view.size() < kMaxEntries)
			_view.push_back(id);
	for (DocId id : edit)
		if (id != kNoDoc && std::find(_edit.begin(), _edit.end(), id) == _edit.end() && _edit.size() < kMaxEntries)
			_edit.push_back(id);
}

int ShadingHistory::viewRank(DocId id) const
{
	return rankIn(_view, id);
}

int ShadingHistory::editRank(DocId id) const
{
	return rankIn(_edit, id);
}

namespace {

// Strengths for ranks 1-3, 4-6 and 7-10. The bar is narrow, so it fades less.
constexpr double kTintSteps[] = { 1.0, 0.55, 0.25 };
constexpr double kBarSteps[] = { 1.0, 0.65, 0.4 };

std::optional<Color> stepColor(int rank, const double (&steps)[3], Color listBackground, Color color)
{
	if (rank <= 0)
		return std::nullopt;
	return mixColors(listBackground, color, steps[std::min((rank - 1) / 3, 2)]);
}

} // namespace

std::optional<Color> ShadingHistory::viewTint(DocId id, Color listBackground, Color viewShade) const
{
	return stepColor(viewRank(id), kTintSteps, listBackground, viewShade);
}

std::optional<Color> ShadingHistory::editBar(DocId id, Color listBackground, Color barColor) const
{
	return stepColor(editRank(id), kBarSteps, listBackground, barColor);
}

} // namespace dp
