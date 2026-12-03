// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// DocumentFilter: matches the displayed name against the filter text as a
// case-insensitive regular expression (std::wregex, ECMAScript, icase,
// "contains" semantics). When the text is not a valid regular expression it
// falls back to a case-insensitive substring match, without an error.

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

	bool matches(const std::wstring& displayName) const;

private:
	std::wstring _text;
	std::optional<std::wregex> _regex;
};

} // namespace dp
