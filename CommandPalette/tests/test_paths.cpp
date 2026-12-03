// Command Palette plugin for Notepad++
// SPDX-License-Identifier: GPL-3.0-or-later
#include "doctest.h"

#include "core/PathQuery.h"

using namespace dp::palette;

TEST_CASE("path query: folder part and name")
{
	PathQuery q = splitPathQuery(L"readme");
	CHECK(q.dir.empty());
	CHECK(q.name == L"readme");

	q = splitPathQuery(L"src\\pl");
	CHECK(q.dir == L"src\\");
	CHECK(q.name == L"pl");

	q = splitPathQuery(L"C:\\dev\\");
	CHECK(q.dir == L"C:\\dev\\");
	CHECK(q.name.empty());

	q = splitPathQuery(L"../docs/a");
	CHECK(q.dir == L"../docs/");
	CHECK(q.name == L"a");

	q = splitPathQuery(L"D:");
	CHECK(q.dir == L"D:\\");
	CHECK(q.name.empty());
}

TEST_CASE("absolute paths")
{
	CHECK(isAbsolutePath(L"C:\\x"));
	CHECK(isAbsolutePath(L"c:/x"));
	CHECK(isAbsolutePath(L"\\\\server\\share"));
	CHECK(isAbsolutePath(L"\\x"));
	CHECK_FALSE(isAbsolutePath(L"src\\x"));
	CHECK_FALSE(isAbsolutePath(L"C:x"));
	CHECK_FALSE(isAbsolutePath(L""));
}

TEST_CASE("Tab completion keeps what was typed")
{
	CHECK(completePath(splitPathQuery(L"src\\pl"), L"plugin", true) == L"src\\plugin\\");
	CHECK(completePath(splitPathQuery(L"src/pl"), L"plugin", true) == L"src/plugin/");
	CHECK(completePath(splitPathQuery(L"rea"), L"README.md", false) == L"README.md");
	CHECK(completePath(splitPathQuery(L""), L"docs", true) == L"docs\\");
}
