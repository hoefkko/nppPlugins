// Log Lexer plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "LogLexer.h"

#include "LogLevels.h"

#include "Scintilla.h"

#include <algorithm>
#include <cstring>

namespace dp::loglexer {

namespace {

// Only the start of a very long line is searched for the level word, so that a
// line of several megabytes (minified JSON, base64) is not copied as a whole.
constexpr Sci_Position kMaxScan = 64 * 1024;

// Scintilla's SCLEX_AUTOMATIC: lexers that are not built into Lexilla.
constexpr int kLexerIdentifier = 1000;

bool isDarkProperty(const char* key) noexcept
{
	return key && std::strcmp(key, kDarkProperty) == 0;
}

const char* styleName(int style) noexcept
{
	switch (style)
	{
	case kStyleDefault: return "default";
	case kStyleLightFirst + 0: return "info";
	case kStyleLightFirst + 1: return "debug";
	case kStyleLightFirst + 2: return "warning";
	case kStyleLightFirst + 3: return "error";
	case kStyleLightFirst + 4: return "fatal";
	case kStyleDarkFirst + 0: return "info.dark";
	case kStyleDarkFirst + 1: return "debug.dark";
	case kStyleDarkFirst + 2: return "warning.dark";
	case kStyleDarkFirst + 3: return "error.dark";
	case kStyleDarkFirst + 4: return "fatal.dark";
	default: return "";
	}
}

} // namespace

int SCI_METHOD LogLexer::Version() const
{
	return Scintilla::lvRelease5;
}

void SCI_METHOD LogLexer::Release()
{
	delete this;
}

const char* SCI_METHOD LogLexer::PropertyNames()
{
	return kDarkProperty;
}

int SCI_METHOD LogLexer::PropertyType(const char* /*name*/)
{
	return SC_TYPE_BOOLEAN;
}

const char* SCI_METHOD LogLexer::DescribeProperty(const char* name)
{
	return isDarkProperty(name) ? "Use the dark colour set (1) or the light one (0). Set by the plugin from the editor background." : "";
}

Sci_Position SCI_METHOD LogLexer::PropertySet(const char* key, const char* val)
{
	if (!isDarkProperty(key))
		return -1;
	const bool dark = val && val[0] == '1';
	if (dark == _dark)
		return -1;
	_dark = dark;
	return 0; // restyle the whole document
}

const char* SCI_METHOD LogLexer::DescribeWordListSets()
{
	return "";
}

Sci_Position SCI_METHOD LogLexer::WordListSet(int /*n*/, const char* /*wl*/)
{
	return -1;
}

void SCI_METHOD LogLexer::Lex(Sci_PositionU startPos, Sci_Position lengthDoc, int /*initStyle*/, Scintilla::IDocument* pAccess)
{
	if (!pAccess)
		return;
	const Sci_Position docLength = pAccess->Length();
	const Sci_Position endPos = std::min(static_cast<Sci_Position>(startPos) + lengthDoc, docLength);

	// Every line is styled on its own, always from its start.
	Sci_Position line = pAccess->LineFromPosition(static_cast<Sci_Position>(startPos));
	Sci_Position lineStart = pAccess->LineStart(line);
	pAccess->StartStyling(lineStart);

	while (lineStart < endPos)
	{
		Sci_Position nextStart = pAccess->LineStart(line + 1);
		if (nextStart <= lineStart || nextStart > docLength)
			nextStart = docLength;
		const Sci_Position lineEnd = std::clamp(pAccess->LineEnd(line), lineStart, nextStart);

		const Sci_Position scanLength = std::min(lineEnd - lineStart, kMaxScan);
		_line.resize(static_cast<std::size_t>(scanLength));
		if (scanLength > 0)
			pAccess->GetCharRange(_line.data(), lineStart, scanLength);

		const Sci_Position lineLength = nextStart - lineStart;
		const LevelMatch match = findLevel(_line);
		if (match)
		{
			// The level colour runs to the end of the line, line end included.
			const auto colourStart = static_cast<Sci_Position>(match.start);
			if (colourStart > 0)
				pAccess->SetStyleFor(colourStart, static_cast<char>(kStyleDefault));
			pAccess->SetStyleFor(lineLength - colourStart, static_cast<char>(styleFor(match.level, _dark)));
		}
		else
		{
			pAccess->SetStyleFor(lineLength, static_cast<char>(kStyleDefault));
		}

		lineStart = nextStart;
		++line;
	}
}

void SCI_METHOD LogLexer::Fold(Sci_PositionU /*startPos*/, Sci_Position /*lengthDoc*/, int /*initStyle*/, Scintilla::IDocument* /*pAccess*/)
{
}

void* SCI_METHOD LogLexer::PrivateCall(int /*operation*/, void* /*pointer*/)
{
	return nullptr;
}

int SCI_METHOD LogLexer::LineEndTypesSupported()
{
	return SC_LINE_END_TYPE_DEFAULT;
}

int SCI_METHOD LogLexer::AllocateSubStyles(int /*styleBase*/, int /*numberStyles*/)
{
	return -1;
}

int SCI_METHOD LogLexer::SubStylesStart(int /*styleBase*/)
{
	return -1;
}

int SCI_METHOD LogLexer::SubStylesLength(int /*styleBase*/)
{
	return 0;
}

int SCI_METHOD LogLexer::StyleFromSubStyle(int subStyle)
{
	return subStyle;
}

int SCI_METHOD LogLexer::PrimaryStyleFromStyle(int style)
{
	return style;
}

void SCI_METHOD LogLexer::FreeSubStyles()
{
}

void SCI_METHOD LogLexer::SetIdentifiers(int /*style*/, const char* /*identifiers*/)
{
}

int SCI_METHOD LogLexer::DistanceToSecondaryStyles()
{
	return 0;
}

const char* SCI_METHOD LogLexer::GetSubStyleBases()
{
	return "";
}

int SCI_METHOD LogLexer::NamedStyles()
{
	return kStyleDarkFirst + kStyleLevels;
}

const char* SCI_METHOD LogLexer::NameOfStyle(int style)
{
	return styleName(style);
}

const char* SCI_METHOD LogLexer::TagsOfStyle(int /*style*/)
{
	return "";
}

const char* SCI_METHOD LogLexer::DescriptionOfStyle(int /*style*/)
{
	return "";
}

const char* SCI_METHOD LogLexer::GetName()
{
	return kLexerName;
}

int SCI_METHOD LogLexer::GetIdentifier()
{
	return kLexerIdentifier;
}

const char* SCI_METHOD LogLexer::PropertyGet(const char* key)
{
	if (isDarkProperty(key))
		return _dark ? "1" : "0";
	return "";
}

} // namespace dp::loglexer
