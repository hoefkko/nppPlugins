// Log Lexer plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Scintilla lexer object (Lexilla's ILexer5 interface) that Notepad++
// creates for each document in the "Log" language.

#pragma once

#include <cstdint> // intptr_t for Sci_Position.h outside MSVC

#include "ILexer.h"

#include <string>

namespace dp::loglexer {

// The language name in Notepad++'s Language menu and in plugins\Config\LogLexer.xml.
inline constexpr const char* kLexerName = "Log";

// "1" for the dark colour set, "0" for the light one. The plugin sets it on both
// views when the theme changes; Scintilla then restyles the visible document.
inline constexpr const char* kDarkProperty = "lexer.log.dark";

class LogLexer final : public Scintilla::ILexer5
{
public:
	explicit LogLexer(bool dark) noexcept : _dark(dark) {}

	// ILexer4
	int SCI_METHOD Version() const override;
	void SCI_METHOD Release() override;
	const char* SCI_METHOD PropertyNames() override;
	int SCI_METHOD PropertyType(const char* name) override;
	const char* SCI_METHOD DescribeProperty(const char* name) override;
	Sci_Position SCI_METHOD PropertySet(const char* key, const char* val) override;
	const char* SCI_METHOD DescribeWordListSets() override;
	Sci_Position SCI_METHOD WordListSet(int n, const char* wl) override;
	void SCI_METHOD Lex(Sci_PositionU startPos, Sci_Position lengthDoc, int initStyle, Scintilla::IDocument* pAccess) override;
	void SCI_METHOD Fold(Sci_PositionU startPos, Sci_Position lengthDoc, int initStyle, Scintilla::IDocument* pAccess) override;
	void* SCI_METHOD PrivateCall(int operation, void* pointer) override;
	int SCI_METHOD LineEndTypesSupported() override;
	int SCI_METHOD AllocateSubStyles(int styleBase, int numberStyles) override;
	int SCI_METHOD SubStylesStart(int styleBase) override;
	int SCI_METHOD SubStylesLength(int styleBase) override;
	int SCI_METHOD StyleFromSubStyle(int subStyle) override;
	int SCI_METHOD PrimaryStyleFromStyle(int style) override;
	void SCI_METHOD FreeSubStyles() override;
	void SCI_METHOD SetIdentifiers(int style, const char* identifiers) override;
	int SCI_METHOD DistanceToSecondaryStyles() override;
	const char* SCI_METHOD GetSubStyleBases() override;
	int SCI_METHOD NamedStyles() override;
	const char* SCI_METHOD NameOfStyle(int style) override;
	const char* SCI_METHOD TagsOfStyle(int style) override;
	const char* SCI_METHOD DescriptionOfStyle(int style) override;

	// ILexer5
	const char* SCI_METHOD GetName() override;
	int SCI_METHOD GetIdentifier() override;
	const char* SCI_METHOD PropertyGet(const char* key) override;

private:
	bool _dark;
	std::string _line; // reused for each line's text
};

} // namespace dp::loglexer
