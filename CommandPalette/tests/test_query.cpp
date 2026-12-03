// Command Palette plugin for Notepad++
// SPDX-License-Identifier: GPL-3.0-or-later
#include "doctest.h"

#include "core/Query.h"

using namespace dp::palette;

TEST_CASE("no prefix searches menu commands")
{
	const Query q = parseQuery(L"  word wrap ");
	CHECK(q.mode == Mode::Actions);
	CHECK(q.text == L"word wrap");
	CHECK(parseQuery(L"").mode == Mode::Actions);
}

TEST_CASE("slash prefixes need a space or the end of the text")
{
	CHECK(parseQuery(L"/d").mode == Mode::Documents);
	CHECK(parseQuery(L"/d ").mode == Mode::Documents);
	const Query d = parseQuery(L"/d  main.cpp");
	CHECK(d.mode == Mode::Documents);
	CHECK(d.text == L"main.cpp");
	CHECK(parseQuery(L"/L json").mode == Mode::Language);
	CHECK(parseQuery(L"/l json").text == L"json");
	CHECK(parseQuery(L"/s work").mode == Mode::Session);
	CHECK(parseQuery(L"/b").mode == Mode::Bookmark);
	CHECK(parseQuery(L"/g TODO ").text == L"TODO ");
	CHECK(parseQuery(L"/g TODO").mode == Mode::Grep);
	CHECK(parseQuery(L"/r").mode == Mode::Recent);
	CHECK(parseQuery(L"/f src\\").mode == Mode::Files);
	CHECK(parseQuery(L"/t base").mode == Mode::Transform);
	CHECK(matchScopePrefix(L"/f").mode == Mode::Files);
	CHECK(matchScopePrefix(L"/T").mode == Mode::Transform);
	CHECK(parseQuery(L"/?").mode == Mode::Help);
	CHECK(parseQuery(L"/").mode == Mode::Help);
	// not a prefix: shows the prefix list
	const Query x = parseQuery(L"/dx");
	CHECK(x.mode == Mode::Help);
	CHECK(parseQuery(L"/x").mode == Mode::Help);
}

TEST_CASE("go to line and column")
{
	Query q = parseQuery(L":");
	CHECK(q.mode == Mode::GoTo);
	CHECK(q.goToValid);
	CHECK_FALSE(q.hasLine);

	q = parseQuery(L":42");
	CHECK(q.goToValid);
	CHECK(q.hasLine);
	CHECK(q.line == 42);
	CHECK_FALSE(q.hasColumn);

	q = parseQuery(L": 42:10");
	CHECK(q.goToValid);
	CHECK(q.line == 42);
	CHECK(q.hasColumn);
	CHECK(q.column == 10);

	q = parseQuery(L":42,7");
	CHECK(q.hasColumn);
	CHECK(q.column == 7);

	q = parseQuery(L":42:");
	CHECK(q.goToValid);
	CHECK_FALSE(q.hasColumn);

	CHECK_FALSE(parseQuery(L":abc").goToValid);
	CHECK_FALSE(parseQuery(L":0").goToValid);
	CHECK_FALSE(parseQuery(L":4:x").goToValid);
	CHECK_FALSE(parseQuery(L":-3").goToValid);
}

TEST_CASE("prefix list")
{
	CHECK(prefixes().size() == 10);
	CHECK(prefixes().front().mode == Mode::Documents);
	CHECK(prefixes().back().mode == Mode::Help);
}

TEST_CASE("scope chips: which text turns into a chip")
{
	ScopeMatch m = matchScopePrefix(L"/d ");
	CHECK(m.found);
	CHECK(m.mode == Mode::Documents);
	CHECK(m.length == 3);

	m = matchScopePrefix(L"/L json");
	CHECK(m.found);
	CHECK(m.mode == Mode::Language);
	CHECK(m.length == 3);

	m = matchScopePrefix(L":42");
	CHECK(m.found);
	CHECK(m.mode == Mode::GoTo);
	CHECK(m.length == 1);

	m = matchScopePrefix(L"/?");
	CHECK(m.found);
	CHECK(m.mode == Mode::Help);
	CHECK(m.length == 2);
	CHECK(matchScopePrefix(L"/? x").length == 3);

	m = matchScopePrefix(L"/d"); // no space needed
	CHECK(m.found);
	CHECK(m.mode == Mode::Documents);
	CHECK(m.length == 2);
	m = matchScopePrefix(L"/gfoo"); // pasted without a space
	CHECK(m.found);
	CHECK(m.mode == Mode::Grep);
	CHECK(m.length == 2);

	CHECK_FALSE(matchScopePrefix(L"/").found);
	CHECK_FALSE(matchScopePrefix(L"/x").found);
	CHECK_FALSE(matchScopePrefix(L"/x ").found);
	CHECK_FALSE(matchScopePrefix(L" /d ").found); // only at the very start
	CHECK_FALSE(matchScopePrefix(L"save").found);
	CHECK_FALSE(matchScopePrefix(L"").found);
}

TEST_CASE("scope chips: prefix and undo text round-trip")
{
	for (const auto& p : prefixes())
	{
		const std::wstring prefix = scopePrefix(p.mode);
		CHECK(prefix == p.prefix);
		// The chip plus the typed text gives the same query as typing it out.
		CHECK(parseQuery(prefix + L"abc").mode == p.mode);
		const ScopeMatch m = matchScopePrefix(prefix);
		CHECK(m.found);
		CHECK(m.mode == p.mode);
		// Backspace on an empty chip must not produce a new chip at once.
		CHECK_FALSE(matchScopePrefix(scopeUndoText(p.mode)).found);
	}
	CHECK(scopeUndoText(Mode::Documents) == L"/");
	CHECK(scopeUndoText(Mode::GoTo).empty());
	CHECK(scopeUndoText(Mode::Help) == L"/");
}
