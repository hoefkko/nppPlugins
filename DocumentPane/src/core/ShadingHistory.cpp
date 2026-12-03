// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ShadingHistory.h"

#include <algorithm>
#include <cmath>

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

Color ShadingHistory::computeBackground(int hc, int ec, int viewRank, int editRank,
                                        Color listBackground, Color viewShade, Color editShade)
{
	Color shade = viewShade;
	if (editRank > 0)
	{
		const int v = hc - viewRank;
		int e = ec - editRank + 1;
		e = e * e;
		const int n = std::max(v + e, 1);
		shade = makeColor((colorRed(viewShade) * v + colorRed(editShade) * e) / n,
		                  (colorGreen(viewShade) * v + colorGreen(editShade) * e) / n,
		                  (colorBlue(viewShade) * v + colorBlue(editShade) * e) / n);
	}
	double t = 1.0;
	if (hc > 0)
		t = std::clamp(static_cast<double>(hc - viewRank + 1) / static_cast<double>(hc), 0.0, 1.0);
	return mixColors(listBackground, shade, t);
}

std::optional<Color> ShadingHistory::background(DocId id, Color listBackground, Color viewShade, Color editShade) const
{
	const int vr = viewRank(id);
	const int er = editRank(id);
	if (vr == 0 && er == 0)
		return std::nullopt;
	return computeBackground(static_cast<int>(_view.size()), static_cast<int>(_edit.size()), vr, er,
	                         listBackground, viewShade, editShade);
}

} // namespace dp
