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
	if (_text.empty())
		return;
	try
	{
		_regex.emplace(_text, std::regex_constants::ECMAScript | std::regex_constants::icase);
	}
	catch (const std::regex_error&)
	{
		_regex.reset(); // substring fallback
	}
}

bool DocumentFilter::matches(const std::wstring& displayName) const
{
	if (_text.empty())
		return true;
	if (_regex)
	{
		try
		{
			return std::regex_search(displayName, *_regex);
		}
		catch (const std::regex_error&)
		{
			// e.g. error_complexity / error_stack at match time: fall through
		}
	}
	return containsNoCase(displayName, _text);
}

} // namespace dp
