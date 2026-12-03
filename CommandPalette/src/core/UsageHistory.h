// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// How often and how recently each palette entry was used, so that commands
// used before rank higher. Keys are stable texts (a menu command's path and
// name, a file path), not command IDs: plugin command IDs change between runs.

#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace dp::palette {

class UsageHistory
{
public:
	static constexpr size_t kMaxEntries = 300;

	void record(const std::wstring& key);
	// 0 for unknown keys; up to ~60 for frequently and recently used ones.
	int bonus(const std::wstring& key) const;
	// Recency rank: 0 for the last used key, 1 for the one before, ...; -1 unknown.
	int recencyRank(const std::wstring& key) const;
	size_t size() const noexcept { return _entries.size(); }

	// Stored as "count<TAB>sequence<TAB>key" lines.
	std::vector<std::wstring> serialize() const;
	void deserialize(const std::vector<std::wstring>& lines);

private:
	struct Entry
	{
		std::uint32_t count = 0;
		std::uint64_t seq = 0; // higher = more recent
	};
	void trim();

	std::unordered_map<std::wstring, Entry> _entries;
	std::uint64_t _nextSeq = 1;
};

} // namespace dp::palette
