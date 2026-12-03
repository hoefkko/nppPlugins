// Log Lexer plugin for Notepad++
// SPDX-License-Identifier: GPL-3.0-or-later
#include "doctest.h"

#include "core/LogLexer.h"
#include "core/LogLevels.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

using namespace dp::loglexer;

namespace {

// Just enough of Scintilla's document for the lexer: text, lines and styles.
class FakeDocument final : public Scintilla::IDocument
{
public:
	static constexpr char kUnstyled = 127;

	explicit FakeDocument(std::string text) : _text(std::move(text)), _styles(_text.size(), kUnstyled)
	{
		_lineStarts.push_back(0);
		for (std::size_t i = 0; i < _text.size(); ++i)
		{
			if (_text[i] == '\n')
				_lineStarts.push_back(static_cast<Sci_Position>(i + 1));
		}
	}

	// The styles as a string: one character per byte, '0' + style for 0..9,
	// 'a' + (style - 10) above and '?' where nothing was styled.
	std::string styles() const
	{
		std::string s;
		for (const char st : _styles)
		{
			if (st == kUnstyled)
				s += '?';
			else
				s += st < 10 ? static_cast<char>('0' + st) : static_cast<char>('a' + st - 10);
		}
		return s;
	}
	void resetStyles() { std::fill(_styles.begin(), _styles.end(), kUnstyled); }

	int SCI_METHOD Version() const override { return Scintilla::dvRelease4; }
	void SCI_METHOD SetErrorStatus(int) override {}
	Sci_Position SCI_METHOD Length() const override { return static_cast<Sci_Position>(_text.size()); }
	void SCI_METHOD GetCharRange(char* buffer, Sci_Position position, Sci_Position lengthRetrieve) const override
	{
		REQUIRE(position >= 0);
		REQUIRE(position + lengthRetrieve <= Length());
		std::memcpy(buffer, _text.data() + position, static_cast<std::size_t>(lengthRetrieve));
	}
	char SCI_METHOD StyleAt(Sci_Position position) const override { return _styles[static_cast<std::size_t>(position)]; }
	Sci_Position SCI_METHOD LineFromPosition(Sci_Position position) const override
	{
		const auto it = std::upper_bound(_lineStarts.begin(), _lineStarts.end(), position);
		return static_cast<Sci_Position>(it - _lineStarts.begin()) - 1;
	}
	Sci_Position SCI_METHOD LineStart(Sci_Position line) const override
	{
		if (line < 0)
			return 0;
		if (line >= static_cast<Sci_Position>(_lineStarts.size()))
			return Length();
		return _lineStarts[static_cast<std::size_t>(line)];
	}
	int SCI_METHOD GetLevel(Sci_Position) const override { return 0; }
	int SCI_METHOD SetLevel(Sci_Position, int) override { return 0; }
	int SCI_METHOD GetLineState(Sci_Position) const override { return 0; }
	int SCI_METHOD SetLineState(Sci_Position, int) override { return 0; }
	void SCI_METHOD StartStyling(Sci_Position position) override { _stylingPos = position; }
	bool SCI_METHOD SetStyleFor(Sci_Position length, char style) override
	{
		REQUIRE(length >= 0);
		REQUIRE(_stylingPos + length <= Length());
		for (Sci_Position i = 0; i < length; ++i)
			_styles[static_cast<std::size_t>(_stylingPos + i)] = style;
		_stylingPos += length;
		return true;
	}
	bool SCI_METHOD SetStyles(Sci_Position length, const char* styles) override
	{
		for (Sci_Position i = 0; i < length; ++i)
			SetStyleFor(1, styles[i]);
		return true;
	}
	void SCI_METHOD DecorationSetCurrentIndicator(int) override {}
	void SCI_METHOD DecorationFillRange(Sci_Position, int, Sci_Position) override {}
	void SCI_METHOD ChangeLexerState(Sci_Position, Sci_Position) override {}
	int SCI_METHOD CodePage() const override { return 65001; }
	bool SCI_METHOD IsDBCSLeadByte(char) const override { return false; }
	const char* SCI_METHOD BufferPointer() override { return _text.c_str(); }
	int SCI_METHOD GetLineIndentation(Sci_Position) override { return 0; }
	Sci_Position SCI_METHOD LineEnd(Sci_Position line) const override
	{
		Sci_Position end = LineStart(line + 1);
		if (line + 1 < static_cast<Sci_Position>(_lineStarts.size()))
		{
			--end; // '\n'
			if (end > LineStart(line) && _text[static_cast<std::size_t>(end - 1)] == '\r')
				--end;
		}
		return end;
	}
	Sci_Position SCI_METHOD GetRelativePosition(Sci_Position positionStart, Sci_Position characterOffset) const override
	{
		return positionStart + characterOffset;
	}
	int SCI_METHOD GetCharacterAndWidth(Sci_Position position, Sci_Position* pWidth) const override
	{
		if (pWidth)
			*pWidth = 1;
		return static_cast<unsigned char>(_text[static_cast<std::size_t>(position)]);
	}

private:
	std::string _text;
	std::vector<char> _styles;
	std::vector<Sci_Position> _lineStarts;
	Sci_Position _stylingPos = 0;
};

std::string lexAll(const std::string& text, bool dark = false)
{
	FakeDocument doc(text);
	LogLexer lexer(dark);
	lexer.Lex(0, doc.Length(), 0, &doc);
	return doc.styles();
}

} // namespace

TEST_CASE("each line gets the colour of its level word up to and including the line end")
{
	const std::string text =
		"a INFO x\n"
		"[warn] y\r\n"
		"plain\n"
		"b ERROR";
	CHECK(lexAll(text) ==
		"001111111"
		"3333333333"
		"000000"
		"0044444");
	CHECK(lexAll(text, true) ==
		"00bbbbbbb"
		"dddddddddd"
		"000000"
		"00eeeee"); // error.dark is style 14 = 'e'
}

TEST_CASE("empty documents and empty lines")
{
	CHECK(lexAll("") == "");
	CHECK(lexAll("\n\n") == "00");
	CHECK(lexAll("fatal\n") == "555555");
}

TEST_CASE("lexing from the middle of a line restyles the whole line")
{
	const std::string text = "x DEBUG one\nINFO two\n";
	FakeDocument doc(text);
	LogLexer lexer(false);
	lexer.Lex(0, doc.Length(), 0, &doc);
	const std::string full = doc.styles();
	doc.resetStyles();
	lexer.Lex(5, 3, 0, &doc); // inside "DEBUG"
	CHECK(doc.styles().substr(0, 12) == full.substr(0, 12));
	CHECK(doc.styles().substr(12) == std::string(text.size() - 12, '?')); // later lines untouched
}

TEST_CASE("the dark property switches the colour set and asks for a restyle only on change")
{
	LogLexer lexer(false);
	CHECK(std::string(lexer.PropertyGet(kDarkProperty)) == "0");
	CHECK(lexer.PropertySet(kDarkProperty, "0") == -1);
	CHECK(lexer.PropertySet(kDarkProperty, "1") == 0);
	CHECK(std::string(lexer.PropertyGet(kDarkProperty)) == "1");
	CHECK(lexer.PropertySet("lexer.cpp.something", "1") == -1);
	CHECK(std::string(lexer.PropertyGet("other")).empty());

	FakeDocument doc("INFO");
	lexer.Lex(0, doc.Length(), 0, &doc);
	CHECK(doc.styles() == "bbbb");
}

TEST_CASE("lexer identity")
{
	LogLexer lexer(false);
	CHECK(std::string(lexer.GetName()) == "Log");
	CHECK(lexer.Version() == Scintilla::lvRelease5);
	CHECK(std::string(lexer.NameOfStyle(kStyleDefault)) == "default");
	CHECK(std::string(lexer.NameOfStyle(styleFor(Level::Warning, true))) == "warning.dark");
	CHECK(lexer.NamedStyles() == 16);
}
