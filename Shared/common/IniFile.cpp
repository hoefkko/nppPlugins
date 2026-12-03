// Shared code for the Notepad++ plugins in this repository (Document Pane, Command Palette)
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "IniFile.h"
#include "StringUtil.h"

#include <fstream>
#include <sstream>

namespace dp {

static std::wstring trim(const std::wstring& s)
{
	const size_t b = s.find_first_not_of(L" \t\r\n");
	if (b == std::wstring::npos)
		return std::wstring();
	const size_t e = s.find_last_not_of(L" \t\r\n");
	return s.substr(b, e - b + 1);
}

bool IniFile::load(const std::filesystem::path& file)
{
	std::ifstream in(file, std::ios::binary);
	if (!in)
		return false;
	std::ostringstream ss;
	ss << in.rdbuf();
	parse(ss.str());
	return true;
}

bool IniFile::save(const std::filesystem::path& file) const
{
	std::error_code ec;
	if (file.has_parent_path())
		std::filesystem::create_directories(file.parent_path(), ec);
	const std::filesystem::path tmp = file.wstring() + L".tmp";
	{
		std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
		if (!out)
			return false;
		const std::string text = serialize();
		out.write(text.data(), static_cast<std::streamsize>(text.size()));
		if (!out)
			return false;
	}
	std::filesystem::rename(tmp, file, ec);
	if (ec)
	{
		std::filesystem::remove(file, ec);
		std::filesystem::rename(tmp, file, ec);
	}
	return !ec;
}

void IniFile::parse(const std::string& utf8Text)
{
	_sections.clear();
	std::string text = utf8Text;
	if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
	    static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF)
		text.erase(0, 3);

	Section* current = nullptr;
	std::istringstream ss(text);
	std::string rawLine;
	while (std::getline(ss, rawLine))
	{
		const std::wstring line = trim(fromUtf8(rawLine));
		if (line.empty() || line[0] == L';' || line[0] == L'#')
			continue;
		if (line.front() == L'[' && line.back() == L']')
		{
			current = &sectionFor(trim(line.substr(1, line.size() - 2)));
			continue;
		}
		const size_t eq = line.find(L'=');
		if (eq == std::wstring::npos || !current)
			continue;
		current->entries.emplace_back(trim(line.substr(0, eq)), trim(line.substr(eq + 1)));
	}
}

std::string IniFile::serialize() const
{
	std::string out;
	for (const auto& s : _sections)
	{
		if (!out.empty())
			out += "\r\n";
		out += "[" + toUtf8(s.name) + "]\r\n";
		for (const auto& [k, v] : s.entries)
			out += toUtf8(k) + "=" + toUtf8(v) + "\r\n";
	}
	return out;
}

const IniFile::Section* IniFile::findSection(const std::wstring& name) const
{
	for (const auto& s : _sections)
		if (foldCase(s.name) == foldCase(name))
			return &s;
	return nullptr;
}

IniFile::Section& IniFile::sectionFor(const std::wstring& name)
{
	for (auto& s : _sections)
		if (foldCase(s.name) == foldCase(name))
			return s;
	_sections.push_back(Section{ name, {} });
	return _sections.back();
}

std::wstring IniFile::get(const std::wstring& section, const std::wstring& key, const std::wstring& def) const
{
	if (const Section* s = findSection(section))
		for (const auto& [k, v] : s->entries)
			if (foldCase(k) == foldCase(key))
				return v;
	return def;
}

bool IniFile::getBool(const std::wstring& section, const std::wstring& key, bool def) const
{
	const std::wstring v = foldCase(get(section, key));
	if (v == L"1" || v == L"true" || v == L"yes" || v == L"on")
		return true;
	if (v == L"0" || v == L"false" || v == L"no" || v == L"off")
		return false;
	return def;
}

int IniFile::getInt(const std::wstring& section, const std::wstring& key, int def) const
{
	const std::wstring v = get(section, key);
	if (v.empty())
		return def;
	try
	{
		return std::stoi(v);
	}
	catch (...)
	{
		return def;
	}
}

void IniFile::set(const std::wstring& section, const std::wstring& key, const std::wstring& value)
{
	Section& s = sectionFor(section);
	for (auto& [k, v] : s.entries)
		if (foldCase(k) == foldCase(key))
		{
			v = value;
			return;
		}
	s.entries.emplace_back(key, value);
}

void IniFile::setBool(const std::wstring& section, const std::wstring& key, bool value)
{
	set(section, key, value ? L"1" : L"0");
}

void IniFile::setInt(const std::wstring& section, const std::wstring& key, int value)
{
	set(section, key, std::to_wstring(value));
}

std::vector<std::wstring> IniFile::getList(const std::wstring& section) const
{
	std::vector<std::wstring> out;
	const int n = getInt(section, L"Count", 0);
	for (int i = 1; i <= n; ++i)
	{
		std::wstring v = get(section, std::to_wstring(i));
		if (!v.empty())
			out.push_back(std::move(v));
	}
	return out;
}

void IniFile::setList(const std::wstring& section, const std::vector<std::wstring>& values)
{
	clearSection(section);
	setInt(section, L"Count", static_cast<int>(values.size()));
	for (size_t i = 0; i < values.size(); ++i)
		set(section, std::to_wstring(i + 1), values[i]);
}

void IniFile::clearSection(const std::wstring& section)
{
	sectionFor(section).entries.clear();
}

} // namespace dp
