// Shared code for the Notepad++ plugins in this repository (Document Pane, Command Palette)
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A small UTF-8 INI reader/writer. The Win32 profile API creates ANSI files
// and caps values at 32 KB, which breaks non-ANSI and long paths, so the
// plugin uses its own format-compatible implementation.

#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace dp {

class IniFile
{
public:
	bool load(const std::filesystem::path& file);
	bool save(const std::filesystem::path& file) const;

	void parse(const std::string& utf8Text);
	std::string serialize() const;

	std::wstring get(const std::wstring& section, const std::wstring& key, const std::wstring& def = L"") const;
	bool getBool(const std::wstring& section, const std::wstring& key, bool def) const;
	int getInt(const std::wstring& section, const std::wstring& key, int def) const;

	void set(const std::wstring& section, const std::wstring& key, const std::wstring& value);
	void setBool(const std::wstring& section, const std::wstring& key, bool value);
	void setInt(const std::wstring& section, const std::wstring& key, int value);

	// A list stored as Count=N, 1=..., 2=... in its own section.
	std::vector<std::wstring> getList(const std::wstring& section) const;
	void setList(const std::wstring& section, const std::vector<std::wstring>& values);

	void clearSection(const std::wstring& section);

private:
	struct Section
	{
		std::wstring name;
		std::vector<std::pair<std::wstring, std::wstring>> entries;
	};
	const Section* findSection(const std::wstring& name) const;
	Section& sectionFor(const std::wstring& name);

	std::vector<Section> _sections;
};

} // namespace dp
