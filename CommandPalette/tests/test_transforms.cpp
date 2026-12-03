// Command Palette plugin for Notepad++
// SPDX-License-Identifier: GPL-3.0-or-later
#include "doctest.h"

#include "core/TextTransforms.h"

using namespace dp::palette::transform;

TEST_CASE("base64 round trip and tolerant decoding")
{
	CHECK(base64Encode("") == "");
	CHECK(base64Encode("f") == "Zg==");
	CHECK(base64Encode("fo") == "Zm8=");
	CHECK(base64Encode("foo") == "Zm9v");
	CHECK(base64Encode("foobar") == "Zm9vYmFy");
	CHECK(base64Encode("\xC3\xA9t\xC3\xA9") == "w6l0w6k=");

	CHECK(base64Decode("Zm9vYmFy") == std::string("foobar"));
	CHECK(base64Decode("Zm9v\r\nYmFy") == std::string("foobar"));
	CHECK(base64Decode("Zm8") == std::string("fo"));     // padding left out
	CHECK(base64Decode("Zm8=") == std::string("fo"));
	CHECK(base64Decode("-_8") == std::string("\xFB\xFF"));  // URL-safe alphabet
	CHECK_FALSE(base64Decode("Zm9v!").has_value());
	CHECK_FALSE(base64Decode("Z").has_value());
	CHECK_FALSE(base64Decode("").has_value());
	CHECK_FALSE(base64Decode("Zm8=Zm8=").has_value());
}

TEST_CASE("utf-8 validation")
{
	CHECK(isValidUtf8("plain"));
	CHECK(isValidUtf8("\xC3\xA9"));
	CHECK(isValidUtf8("\xF0\x9F\x98\x80"));
	CHECK_FALSE(isValidUtf8("\xC3"));
	CHECK_FALSE(isValidUtf8("\xFF"));
	CHECK_FALSE(isValidUtf8("\xC0\xAF"));     // overlong
	CHECK_FALSE(isValidUtf8("\xED\xA0\x80")); // surrogate
}

TEST_CASE("url encoding")
{
	CHECK(urlEncode("a b&c=d/\xC3\xA9~") == "a%20b%26c%3Dd%2F%C3%A9~");
	CHECK(urlDecode("a%20b%26c%3dd%2F%C3%A9~") == "a b&c=d/\xC3\xA9~");
	CHECK(urlDecode("100%") == "100%");
	CHECK(urlDecode("%zz+%4") == "%zz+%4");
}

TEST_CASE("json pretty-print and compact")
{
	const auto pretty = formatJson(R"({"a":1,"b":[true,null,{"c":"x, y"}],"e":{},"f":[]})", true, "  ", "\n");
	REQUIRE(pretty.has_value());
	CHECK(*pretty == "{\n  \"a\": 1,\n  \"b\": [\n    true,\n    null,\n    {\n      \"c\": \"x, y\"\n    }\n  ],\n"
	                 "  \"e\": {},\n  \"f\": []\n}");
	const auto compact = formatJson(*pretty, false, "", "");
	REQUIRE(compact.has_value());
	CHECK(*compact == R"({"a":1,"b":[true,null,{"c":"x, y"}],"e":{},"f":[]})");

	// values are copied as written
	CHECK(formatJson("[1.50e+3, -0, \"\\u00e9\\\"\"]", false, "", "") == std::string("[1.50e+3,-0,\"\\u00e9\\\"\"]"));
	CHECK(formatJson("[1]", true, "\t", "\r\n") == std::string("[\r\n\t1\r\n]"));
	CHECK(formatJson("\"text\"", true, "  ", "\n") == std::string("\"text\""));

	CHECK_FALSE(formatJson("hello world", true, "  ", "\n").has_value());
	CHECK_FALSE(formatJson("{\"a\":1", true, "  ", "\n").has_value());
	CHECK_FALSE(formatJson("[1 2]", true, "  ", "\n").has_value());
	CHECK_FALSE(formatJson("[1,]", true, "  ", "\n").has_value());
	CHECK_FALSE(formatJson("{\"a\" 1}", true, "  ", "\n").has_value());
	CHECK_FALSE(formatJson("[\"open]", true, "  ", "\n").has_value());
	CHECK_FALSE(formatJson("[01x]", true, "  ", "\n").has_value());
	CHECK_FALSE(formatJson("   ", true, "  ", "\n").has_value());
	CHECK_FALSE(formatJson("[1]]", true, "  ", "\n").has_value());
}

TEST_CASE("lines: split, sort, dedupe")
{
	bool endsWithBreak = false;
	auto lines = splitLines("a\r\nb\nc\rd", &endsWithBreak);
	CHECK(lines.size() == 4);
	CHECK_FALSE(endsWithBreak);
	lines = splitLines("a\nb\n", &endsWithBreak);
	CHECK(lines.size() == 2);
	CHECK(endsWithBreak);

	CHECK(naturalCompare("file2", "file10") < 0);
	CHECK(naturalCompare("File2", "file2") != 0);
	CHECK(naturalCompare("apple", "Banana") < 0);
	CHECK(naturalCompare("x007", "x7") != 0);

	CHECK(sortLines("pear\nApple\nbanana\n", "\n", false) == "Apple\nbanana\npear\n");
	CHECK(sortLines("item10\r\nitem2\r\nitem1", "\r\n", false) == "item1\r\nitem2\r\nitem10");
	CHECK(sortLines("a\nc\nb", "\n", true) == "c\nb\na");

	CHECK(removeDuplicateLines("b\na\nb\nc\na\n", "\n") == "b\na\nc\n");
	CHECK(removeDuplicateLines("x\r\nx", "\r\n") == "x");
}
