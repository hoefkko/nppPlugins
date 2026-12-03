// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "UsageHistory.h"

#include <algorithm>

namespace dp::palette {

void UsageHistory::record(const std::wstring& key)
{
	if (key.empty())
		return;
	Entry& e = _entries[key];
	++e.count;
	e.seq = _nextSeq++;
	trim();
}

int UsageHistory::recencyRank(const std::wstring& key) const
{
	auto it = _entries.find(key);
	if (it == _entries.end())
		return -1;
	int rank = 0;
	for (const auto& [k, e] : _entries)
		if (e.seq > it->second.seq)
			++rank;
	return rank;
}

int UsageHistory::bonus(const std::wstring& key) const
{
	auto it = _entries.find(key);
	if (it == _entries.end())
		return 0;
	const int frequency = static_cast<int>(std::min<std::uint32_t>(it->second.count, 10)) * 3; // up to 30
	const int rank = recencyRank(key);
	const int recency = rank < 30 ? 30 - rank : 0; // up to 30
	return frequency + recency;
}

void UsageHistory::trim()
{
	if (_entries.size() <= kMaxEntries)
		return;
	// Drop the least recently used entries.
	std::vector<std::pair<std::uint64_t, std::wstring>> bySeq;
	bySeq.reserve(_entries.size());
	for (const auto& [k, e] : _entries)
		bySeq.emplace_back(e.seq, k);
	std::sort(bySeq.begin(), bySeq.end());
	for (size_t i = 0; i + kMaxEntries < bySeq.size(); ++i)
		_entries.erase(bySeq[i].second);
}

std::vector<std::wstring> UsageHistory::serialize() const
{
	std::vector<std::pair<std::uint64_t, const std::wstring*>> order;
	for (const auto& [k, e] : _entries)
		order.emplace_back(e.seq, &k);
	std::sort(order.begin(), order.end()); // oldest first, so loading keeps the order
	std::vector<std::wstring> out;
	out.reserve(order.size());
	for (const auto& [seq, k] : order)
		out.push_back(std::to_wstring(_entries.at(*k).count) + L"\t" + std::to_wstring(seq) + L"\t" + *k);
	return out;
}

void UsageHistory::deserialize(const std::vector<std::wstring>& lines)
{
	_entries.clear();
	_nextSeq = 1;
	for (const auto& line : lines)
	{
		const size_t a = line.find(L'\t');
		const size_t b = a == std::wstring::npos ? a : line.find(L'\t', a + 1);
		if (b == std::wstring::npos || b + 1 >= line.size())
			continue;
		Entry e;
		try
		{
			e.count = static_cast<std::uint32_t>(std::stoul(line.substr(0, a)));
			e.seq = std::stoull(line.substr(a + 1, b - a - 1));
		}
		catch (...)
		{
			continue;
		}
		_entries[line.substr(b + 1)] = e;
		_nextSeq = std::max(_nextSeq, e.seq + 1);
	}
	trim();
}

} // namespace dp::palette
