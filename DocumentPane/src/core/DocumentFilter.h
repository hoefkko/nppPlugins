// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// DocumentFilter: matches the file name against the filter text as a
// case-insensitive regular expression (std::wregex, ECMAScript, icase,
// "contains" semantics). When the text is not a valid regular expression it
// falls back to a case-insensitive substring match, without an error.
//
// A filter text with a forward slash is matched against the full path
// instead, and each slash in it stands for either path separator:
// "conf/" finds every document in a folder whose name ends in "conf". The
// backslash cannot be that sign, it is the escape character of the regular
// expression ("\d", "\.").

#pragma once

#include <optional>
#include <regex>
#include <string>

namespace dp {

class DocumentFilter
{
public:
	void setText(const std::wstring& text);
	const std::wstring& text() const noexcept { return _text; }

	bool empty() const noexcept { return _text.empty(); }
	// True when the text compiled as a regular expression.
	bool isRegex() const noexcept { return _regex.has_value(); }

	// True when the text has a forward slash: the full path is matched.
	bool matchesPath() const noexcept { return _pathMode; }

	// `name` is the file name shown in the list, `path` the full path (the
	// name again for an untitled document).
	bool matches(const std::wstring& name, const std::wstring& path) const;
	bool matches(const std::wstring& name) const { return matches(name, name); }

private:
	std::wstring _text;
	std::wstring _needle; // substring fallback: the text, slashes as backslashes in path mode
	bool _pathMode = false;
	std::optional<std::wregex> _regex;
};

} // namespace dp
