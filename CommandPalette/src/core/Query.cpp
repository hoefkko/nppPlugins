// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "Query.h"

#include <cwctype>

namespace dp::palette {

namespace {

std::wstring_view trimStart(std::wstring_view s)
{
	size_t i = 0;
	while (i < s.size() && std::iswspace(static_cast<std::wint_t>(s[i])))
		++i;
	return s.substr(i);
}

std::wstring_view trim(std::wstring_view s)
{
	s = trimStart(s);
	while (!s.empty() && std::iswspace(static_cast<std::wint_t>(s.back())))
		s.remove_suffix(1);
	return s;
}

// Parses digits only; false for anything else or an empty string.
bool parseNumber(std::wstring_view s, long long& out)
{
	if (s.empty() || s.size() > 12)
		return false;
	long long v = 0;
	for (wchar_t c : s)
	{
		if (c < L'0' || c > L'9')
			return false;
		v = v * 10 + (c - L'0');
	}
	out = v;
	return true;
}

Query parseGoTo(std::wstring_view rest)
{
	Query q;
	q.mode = Mode::GoTo;
	rest = trim(rest);
	q.text = std::wstring(rest);
	if (rest.empty())
	{
		q.goToValid = true; // ":" alone: show the current position
		return q;
	}
	// "N", "N:C", also "N,C" (some editors use a comma)
	size_t sep = rest.find_first_of(L":,");
	const std::wstring_view lineText = trim(rest.substr(0, sep));
	if (!parseNumber(lineText, q.line) || q.line < 1)
		return q;
	q.hasLine = true;
	if (sep != std::wstring_view::npos)
	{
		const std::wstring_view colText = trim(rest.substr(sep + 1));
		if (colText.empty())
		{
			q.goToValid = true; // "42:" while typing the column
			return q;
		}
		if (!parseNumber(colText, q.column) || q.column < 1)
			return q;
		q.hasColumn = true;
	}
	q.goToValid = true;
	return q;
}

} // namespace

const std::vector<PrefixInfo>& prefixes()
{
	static const std::vector<PrefixInfo> list = {
		{ L"/d ", Mode::Documents }, { L":", Mode::GoTo },        { L"/f ", Mode::Files },
		{ L"/l ", Mode::Language },  { L"/s ", Mode::Session },    { L"/b ", Mode::Bookmark },
		{ L"/g ", Mode::Grep },      { L"/t ", Mode::Transform },  { L"/r ", Mode::Recent },
		{ L"/?", Mode::Help },
	};
	return list;
}

ScopeMatch matchScopePrefix(std::wstring_view text)
{
	ScopeMatch m;
	if (text.empty())
		return m;
	if (text[0] == L':')
	{
		m.found = true;
		m.mode = Mode::GoTo;
		m.length = 1;
		return m;
	}
	if (text.size() < 2 || text[0] != L'/')
		return m;
	switch (std::towlower(static_cast<std::wint_t>(text[1])))
	{
		case L'?': m.mode = Mode::Help; break;
		case L'd': m.mode = Mode::Documents; break;
		case L'f': m.mode = Mode::Files; break;
		case L't': m.mode = Mode::Transform; break;
		case L'l': m.mode = Mode::Language; break;
		case L's': m.mode = Mode::Session; break;
		case L'b': m.mode = Mode::Bookmark; break;
		case L'g': m.mode = Mode::Grep; break;
		case L'r': m.mode = Mode::Recent; break;
		default: return m;
	}
	// The letter alone is enough; a space typed or pasted after it belongs
	// to the prefix too.
	m.found = true;
	m.length = (text.size() > 2 && std::iswspace(static_cast<std::wint_t>(text[2]))) ? 3 : 2;
	return m;
}

std::wstring scopePrefix(Mode mode)
{
	for (const auto& p : prefixes())
		if (p.mode == mode)
			return p.prefix;
	return {};
}

std::wstring scopeUndoText(Mode mode)
{
	// "/" lists the prefixes, the next letter picks one again.
	return mode == Mode::GoTo ? std::wstring() : std::wstring(L"/");
}

Query parseQuery(std::wstring_view input)
{
	const std::wstring_view s = trimStart(input);
	if (!s.empty() && s[0] == L':')
		return parseGoTo(s.substr(1));

	if (s.size() >= 2 && s[0] == L'/')
	{
		Mode mode = Mode::Help;
		bool known = true;
		switch (std::towlower(static_cast<std::wint_t>(s[1])))
		{
			case L'd': mode = Mode::Documents; break;
			case L'f': mode = Mode::Files; break;
			case L't': mode = Mode::Transform; break;
			case L'l': mode = Mode::Language; break;
			case L's': mode = Mode::Session; break;
			case L'b': mode = Mode::Bookmark; break;
			case L'g': mode = Mode::Grep; break;
			case L'r': mode = Mode::Recent; break;
			case L'?': mode = Mode::Help; break;
			default: known = false; break;
		}
		// A prefix is the letter followed by a space or the end of the text
		// ("/d", "/d foo"); "/dx" is not a prefix.
		if (known && (s.size() == 2 || std::iswspace(static_cast<std::wint_t>(s[2])) || mode == Mode::Help))
		{
			Query q;
			q.mode = mode;
			q.text = std::wstring(trimStart(s.substr(2)));
			return q;
		}
		// Unknown "/x": show the prefix list filtered by what was typed.
		Query q;
		q.mode = Mode::Help;
		q.text = std::wstring(s);
		return q;
	}
	if (s == L"/")
	{
		Query q;
		q.mode = Mode::Help;
		return q;
	}

	Query q;
	q.mode = Mode::Actions;
	q.text = std::wstring(trim(s));
	return q;
}

} // namespace dp::palette
