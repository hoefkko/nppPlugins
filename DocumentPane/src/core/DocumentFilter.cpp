// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "DocumentFilter.h"
#include "StringUtil.h"

namespace dp {

void DocumentFilter::setText(const std::wstring& text)
{
	if (text == _text)
		return;
	_text = text;
	_regex.reset();
	_needle = _text;
	_pathMode = _text.find(L'/') != std::wstring::npos;
	if (_text.empty())
		return;

	std::wstring pattern = _text;
	if (_pathMode)
	{
		// Each slash matches a backslash or a slash of the path.
		pattern.clear();
		for (wchar_t c : _text)
		{
			if (c == L'/')
				pattern += L"[\\\\/]";
			else
				pattern += c;
		}
		for (wchar_t& c : _needle)
			if (c == L'/')
				c = L'\\';
	}
	try
	{
		_regex.emplace(pattern, std::regex_constants::ECMAScript | std::regex_constants::icase);
	}
	catch (const std::regex_error&)
	{
		_regex.reset(); // substring fallback
	}
}

bool DocumentFilter::matches(const std::wstring& name, const std::wstring& path) const
{
	if (_text.empty())
		return true;
	const std::wstring& subject = _pathMode ? path : name;
	if (_regex)
	{
		try
		{
			return std::regex_search(subject, *_regex);
		}
		catch (const std::regex_error&)
		{
			// e.g. error_complexity / error_stack at match time: fall through
		}
	}
	if (!_pathMode)
		return containsNoCase(subject, _needle);
	// Substring fallback on a path: both separators count as the same.
	std::wstring normalized = subject;
	for (wchar_t& c : normalized)
		if (c == L'/')
			c = L'\\';
	return containsNoCase(normalized, _needle);
}

} // namespace dp
