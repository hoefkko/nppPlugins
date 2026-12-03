// Log Lexer plugin for Notepad++
// SPDX-License-Identifier: GPL-3.0-or-later
#include "doctest.h"

#include "core/LogLevels.h"

#include <string_view>

using namespace dp::loglexer;

namespace {

Level levelOf(std::string_view line)
{
	return findLevel(line).level;
}

std::string_view colouredPart(std::string_view line)
{
	const LevelMatch m = findLevel(line);
	return m ? line.substr(m.start) : std::string_view{};
}

} // namespace

TEST_CASE("the level words and their variants")
{
	CHECK(levelOf("2026-12-03 10:00:00 INFO started") == Level::Info);
	CHECK(levelOf("Information: started") == Level::Info);
	CHECK(levelOf("debug: x = 1") == Level::Debug);
	CHECK(levelOf("Debugging the thing") == Level::Debug);
	CHECK(levelOf("WARN disk almost full") == Level::Warning);
	CHECK(levelOf("Warning: disk almost full") == Level::Warning);
	CHECK(levelOf("ERROR could not open") == Level::Error);
	CHECK(levelOf("2 errors found") == Level::Error);
	CHECK(levelOf("Failure while saving") == Level::Error);
	CHECK(levelOf("CRITICAL out of memory") == Level::Fatal);
	CHECK(levelOf("Fatal: giving up") == Level::Fatal);
	CHECK(levelOf("nothing to see here") == Level::None);
	CHECK(levelOf("") == Level::None);
}

TEST_CASE("Qt message functions")
{
	CHECK(levelOf("qInfo() << x") == Level::Info);
	CHECK(levelOf("qDebug() << x") == Level::Debug);
	CHECK(levelOf("qWarning() << x") == Level::Warning);
	CHECK(levelOf("qCritical() << x") == Level::Error); // an error, not fatal, as in the UDL
	CHECK(levelOf("qFatal(\"x\")") == Level::Fatal);
}

TEST_CASE("words only match at the start of a word")
{
	CHECK(levelOf("NoErrors were found") == Level::None);
	CHECK(levelOf("MyErrorHandler ready") == Level::None);
	CHECK(levelOf("my_error_count=0") == Level::None);
	CHECK(levelOf("x1error") == Level::None);
	CHECK(levelOf("ünfo") == Level::None);
	CHECK(levelOf("error_count=3") == Level::Error); // '_' ends the word
	CHECK(levelOf("error42") == Level::Error);
}

TEST_CASE("err, fail and crit only next to a bracket, colon or bar")
{
	CHECK(levelOf("[ERR] boom") == Level::Error);
	CHECK(levelOf("(err) boom") == Level::Error);
	CHECK(levelOf("<err> boom") == Level::Error);
	CHECK(levelOf("|err| boom") == Level::Error);
	CHECK(levelOf("err: boom") == Level::Error);
	CHECK(levelOf("[failed] boom") == Level::Error);
	CHECK(levelOf("fail: boom") == Level::Error);
	CHECK(levelOf("<crit> boom") == Level::Fatal);
	CHECK(levelOf("crit| boom") == Level::Fatal);

	CHECK(levelOf("this will fail later") == Level::None);
	CHECK(levelOf("failed: boom") == Level::None); // only the whole short word before a closer
	CHECK(levelOf("err on the side of caution") == Level::None);
	CHECK(levelOf("criteria met") == Level::None);
	CHECK(levelOf("crit. section") == Level::None);
}

TEST_CASE("the first level word on the line wins")
{
	CHECK(levelOf("INFO retrying after error") == Level::Info);
	CHECK(levelOf("request failed with error, fatal") == Level::Error);
	CHECK(levelOf("this will fail [ERR]") == Level::Error);
}

TEST_CASE("the colour starts at the word, or at an opening bracket before it")
{
	CHECK(colouredPart("10:00 INFO started") == "INFO started");
	CHECK(colouredPart("10:00 [INFO] started") == "[INFO] started");
	CHECK(colouredPart("10:00|warn|disk") == "|warn|disk");
	CHECK(colouredPart("10:00 <crit> x") == "<crit> x");
	CHECK(colouredPart("fail: x") == "fail: x");
	CHECK(findLevel("ERROR").start == 0);
	CHECK(findLevel("[ERROR").start == 0);
}

TEST_CASE("case is ignored")
{
	CHECK(levelOf("eRrOr") == Level::Error);
	CHECK(levelOf("[CRIT]") == Level::Fatal);
	CHECK(levelOf("QFATAL") == Level::Fatal);
}

TEST_CASE("styles of the light and dark sets")
{
	CHECK(styleFor(Level::None, false) == kStyleDefault);
	CHECK(styleFor(Level::None, true) == kStyleDefault);
	CHECK(styleFor(Level::Info, false) == 1);
	CHECK(styleFor(Level::Fatal, false) == 5);
	CHECK(styleFor(Level::Info, true) == 11);
	CHECK(styleFor(Level::Fatal, true) == 15);

	for (const Level level : {Level::Info, Level::Debug, Level::Warning, Level::Error, Level::Fatal})
	{
		CHECK(levelOfStyle(styleFor(level, false)) == level);
		CHECK(levelOfStyle(styleFor(level, true)) == level);
	}
	CHECK(levelOfStyle(0) == Level::None);
	CHECK(levelOfStyle(6) == Level::None);
	CHECK(levelOfStyle(10) == Level::None);
	CHECK(levelOfStyle(16) == Level::None);
}

TEST_CASE("dark backgrounds")
{
	CHECK(isDarkBackground(dp::makeColor(0x23, 0x26, 0x29)));  // Log (Dark)
	CHECK(isDarkBackground(dp::makeColor(0, 0, 0)));
	CHECK(isDarkBackground(dp::makeColor(0x3F, 0x3F, 0x3F)));  // Notepad++ Dark Mode Default
	CHECK_FALSE(isDarkBackground(dp::makeColor(0xFF, 0xFF, 0xFF)));
	CHECK_FALSE(isDarkBackground(dp::makeColor(0xFF, 0xFF, 0xE0))); // light yellow
	CHECK_FALSE(isDarkBackground(dp::makeColor(0xC0, 0xC0, 0xC0)));
}
