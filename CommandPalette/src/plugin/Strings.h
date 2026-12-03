// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Every text the user sees, in one place (English).

#pragma once

namespace dp::palette::str {

inline constexpr const wchar_t* PluginName = L"Command Palette";
inline constexpr const wchar_t* Version = L"1.0.0";
// TODO: replace with the real repository URL before publishing.
inline constexpr const wchar_t* SourceUrl = L"https://github.com/your-account/npp-plugins";

// Plugins menu
inline constexpr const wchar_t* MenuPalette = L"Command Palette";
inline constexpr const wchar_t* MenuDocuments = L"Go to Document";
inline constexpr const wchar_t* MenuGoToLine = L"Go to Line";
inline constexpr const wchar_t* MenuSearch = L"Search in Document";
inline constexpr const wchar_t* MenuFiles = L"Open File";
inline constexpr const wchar_t* MenuTransform = L"Transform Text";
inline constexpr const wchar_t* MenuAbout = L"About";

// Popup
inline constexpr const wchar_t* Cue = L"Search commands…   (type /? for documents, lines, languages and more)";
inline constexpr const wchar_t* Breadcrumb = L" › "; // "File › Save"
inline constexpr const wchar_t* NoMatches = L"No matches";
inline constexpr const wchar_t* Checked = L"✓";

// Scope chips: the label in the search field and the placeholder after it.
inline constexpr const wchar_t* ScopeDocuments = L"Documents";
inline constexpr const wchar_t* ScopeGoTo = L"Line";
inline constexpr const wchar_t* ScopeFiles = L"Files";
inline constexpr const wchar_t* ScopeTransform = L"Transform";
inline constexpr const wchar_t* ScopeLanguage = L"Language";
inline constexpr const wchar_t* ScopeSession = L"Sessions";
inline constexpr const wchar_t* ScopeBookmark = L"Bookmarks";
inline constexpr const wchar_t* ScopeGrep = L"Search";
inline constexpr const wchar_t* ScopeRecent = L"Recent";
inline constexpr const wchar_t* ScopeHelp = L"Prefixes";
inline constexpr const wchar_t* CueDocuments = L"Search open documents…";
inline constexpr const wchar_t* CueGoTo = L"Line number, or line:column";
inline constexpr const wchar_t* CueFiles = L"File name, or a path (Tab completes)…";
inline constexpr const wchar_t* CueTransform = L"Search text transforms…";
inline constexpr const wchar_t* CueLanguage = L"Search languages…";
inline constexpr const wchar_t* CueSession = L"Search sessions…";
inline constexpr const wchar_t* CueBookmark = L"Search bookmarked lines…";
inline constexpr const wchar_t* CueGrep = L"Search this document…";
inline constexpr const wchar_t* CueRecent = L"Search recently closed files…";
inline constexpr const wchar_t* CueHelp = L"Filter prefixes…";

// Prefix help (/?)
inline constexpr const wchar_t* HelpDocuments = L"Switch to an open document";
inline constexpr const wchar_t* HelpGoTo = L"Go to a line, or line:column (\":\" alone shows where you are)";
inline constexpr const wchar_t* HelpFiles = L"Open a file from this document's folder, or type a path (Tab completes)";
inline constexpr const wchar_t* HelpTransform = L"Change the selected text: case, Base64, URL encoding, JSON, sort, remove duplicates";
inline constexpr const wchar_t* HelpLanguage = L"Set the language and syntax highlighting (user-defined languages too)";
inline constexpr const wchar_t* HelpSession = L"Load a saved session, or save the current one";
inline constexpr const wchar_t* HelpBookmark = L"Jump to a bookmarked line in this document";
inline constexpr const wchar_t* HelpGrep = L"Search this document as you type, jump to a line";
inline constexpr const wchar_t* HelpRecent = L"Reopen a recently closed file";
inline constexpr const wchar_t* HelpHelp = L"This list";
inline constexpr const wchar_t* HelpActionsHint = L"Without a prefix: search all menu commands, also those of plugins";

// Go to line
inline constexpr const wchar_t* GoToCurrentFmt = L"Line %lld, column %lld";
inline constexpr const wchar_t* GoToCurrentDetailFmt = L"%lld lines. Type a line number, or line:column";
inline constexpr const wchar_t* GoToLineFmt = L"Go to line %lld";
inline constexpr const wchar_t* GoToLineColFmt = L"Go to line %lld, column %lld";
inline constexpr const wchar_t* GoToOutOfRangeFmt = L"The document has %lld lines";
inline constexpr const wchar_t* GoToInvalid = L"Type a line number, or line:column, e.g. :42 or :42:10";

// Actions with an empty box
inline constexpr const wchar_t* RecentlyUsed = L"Recently used";
inline constexpr const wchar_t* AllCommands = L"All commands";

// Files
inline constexpr const wchar_t* FilesParent = L"Parent folder";
inline constexpr const wchar_t* FilesNotFound = L"Folder not found";
inline constexpr const wchar_t* FilesEmpty = L"No files in this folder";
inline constexpr const wchar_t* FilesMoreFmt = L"Showing the first %d entries";
inline constexpr const wchar_t* SizeBytesFmt = L"%lld B";
inline constexpr const wchar_t* SizeKbFmt = L"%lld KB";
inline constexpr const wchar_t* SizeMbFmt = L"%.1f MB";
inline constexpr const wchar_t* SizeGbFmt = L"%.1f GB";

// Text transforms
inline constexpr const wchar_t* TransformUpper = L"UPPER CASE";
inline constexpr const wchar_t* TransformLower = L"lower case";
inline constexpr const wchar_t* TransformBase64Encode = L"Base64 encode";
inline constexpr const wchar_t* TransformBase64Decode = L"Base64 decode";
inline constexpr const wchar_t* TransformUrlEncode = L"URL encode";
inline constexpr const wchar_t* TransformUrlDecode = L"URL decode";
inline constexpr const wchar_t* TransformJsonPretty = L"JSON pretty-print";
inline constexpr const wchar_t* TransformJsonCompact = L"JSON compact";
inline constexpr const wchar_t* TransformSort = L"Sort lines";
inline constexpr const wchar_t* TransformSortDesc = L"Sort lines descending";
inline constexpr const wchar_t* TransformDedupe = L"Remove duplicate lines";
inline constexpr const wchar_t* TransformOnSelection = L"selection";
inline constexpr const wchar_t* TransformOnDocument = L"whole document";
inline constexpr const wchar_t* TransformNoChange = L"no change";
inline constexpr const wchar_t* TransformNotBase64 = L"not Base64 text";
inline constexpr const wchar_t* TransformNotJson = L"not valid JSON";
inline constexpr const wchar_t* TransformNotText = L"the result is not text";
inline constexpr const wchar_t* TransformMulti = L"Text transforms work on one selection, not on several or a column selection";
inline constexpr const wchar_t* TransformReadOnly = L"The document is read-only";
inline constexpr const wchar_t* TransformFailedTitle = L"Command Palette";
inline constexpr const wchar_t* TransformFailedFmt = L"%s: %s.";

// Languages
inline constexpr const wchar_t* LanguageUser = L"User-defined language";
inline constexpr const wchar_t* LanguageCurrent = L"current";

// Sessions
inline constexpr const wchar_t* SessionFilesFmt = L"%d files";
inline constexpr const wchar_t* SessionLoadFile = L"Load session from file…";
inline constexpr const wchar_t* SessionSaveCurrent = L"Save current session as…";
inline constexpr const wchar_t* SessionFilter = L"Session files (*.xml)\0*.xml\0All files (*.*)\0*.*\0";
inline constexpr const wchar_t* SessionNone = L"No saved sessions known yet: load or save one below and it is listed here next time";

// Bookmarks
inline constexpr const wchar_t* BookmarkNone = L"No bookmarks in this document";
inline constexpr const wchar_t* LineFmt = L"line %lld";
inline constexpr const wchar_t* EmptyLine = L"(empty line)";

// Search
inline constexpr const wchar_t* GrepType = L"Type to search this document";
inline constexpr const wchar_t* GrepMoreFmt = L"Showing the first %lld matching lines";
inline constexpr const wchar_t* GrepSearchingFmt = L"Searching… %lld%%";

// Recent files
inline constexpr const wchar_t* RecentNone = L"No recently closed files";

// About
inline constexpr const wchar_t* AboutTitle = L"About Command Palette";
inline constexpr const wchar_t* AboutTextFmt =
	L"Command Palette %s\n\n"
	L"Search Notepad++'s menu commands, open documents, languages, sessions, bookmarks and more from one box.\n"
	L"Type /? in the palette to see the prefixes.\n\n"
	L"Licensed under the GNU General Public License v3.0 or later.\n%s";

} // namespace dp::palette::str
