// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// All user-visible strings in one place (English only for now). Dialog
// templates in DocumentPane.rc are filled from these at run time, so a
// translation only has to touch this file.

#pragma once

namespace dp::str {

// Plugin
inline constexpr const wchar_t* PluginName = L"Document Pane";
inline constexpr const wchar_t* PanelTitle = L"Documents";
// Shown after the title: the number of documents, or "shown of all" while filtering.
inline constexpr const wchar_t* PanelCountFmt = L"%d";
inline constexpr const wchar_t* PanelCountFilteredFmt = L"%d of %d";
// In front of the folder that tells same-named files apart: "app.xml — server\conf".
inline constexpr const wchar_t* FolderHintPrefix = L"— ";
inline constexpr const wchar_t* Version = L"1.0.0";
// TODO before publishing: point this at the public repository.
inline constexpr const wchar_t* SourceUrl = L"https://github.com/YOUR-ACCOUNT/npp-document-pane";

// Plugins menu
inline constexpr const wchar_t* MenuShowPane = L"Show Document Pane";
inline constexpr const wchar_t* MenuPrevious = L"Previous Document";
inline constexpr const wchar_t* MenuNext = L"Next Document";
inline constexpr const wchar_t* MenuShowActive = L"Show Active Document";
inline constexpr const wchar_t* MenuFilter = L"Filter Documents";
inline constexpr const wchar_t* MenuCloseUntitled = L"Close Untitled Documents";
inline constexpr const wchar_t* MenuSettings = L"Settings...";
inline constexpr const wchar_t* MenuAbout = L"About";

// Panel toolbar tooltips
inline constexpr const wchar_t* TipNew = L"New";
inline constexpr const wchar_t* TipOpen = L"Open...";
inline constexpr const wchar_t* TipSave = L"Save";
inline constexpr const wchar_t* TipSaveAs = L"Save As...";
inline constexpr const wchar_t* TipPrevious = L"Previous Document";
inline constexpr const wchar_t* TipNext = L"Next Document";
inline constexpr const wchar_t* TipShowActive = L"Show Active Document";

// Filter
inline constexpr const wchar_t* FilterCue = L"Filter…";
inline constexpr const wchar_t* FilterClearTip = L"Clear filter";

// Row tooltips
inline constexpr const wchar_t* TipModifiedOnDisk = L"The document has been modified by another application.";
inline constexpr const wchar_t* TipDeletedOnDisk = L"The document has been deleted on disk.";
inline constexpr const wchar_t* TipCloseButton = L"Close";
inline constexpr const wchar_t* TipLastEdited = L"Last edited: ";
inline constexpr const wchar_t* TipCreated = L"Created: ";
inline constexpr const wchar_t* TipViewedRank = L"Viewed: ";
inline constexpr const wchar_t* TipEditedRank = L"Edited: ";
// Places in the view and edit histories (ShadingHistory::kMaxEntries).
inline constexpr const wchar_t* TipRanks[] = {
	L"most recent",     L"2nd most recent", L"3rd most recent", L"4th most recent", L"5th most recent",
	L"6th most recent", L"7th most recent", L"8th most recent", L"9th most recent", L"10th most recent",
};

// Context menu
inline constexpr const wchar_t* CtxOpenWith = L"Open With";
inline constexpr const wchar_t* CtxOpenWithOther = L"Choose another app…";
inline constexpr const wchar_t* CtxOpenWithNone = L"(no applications)";
inline constexpr const wchar_t* CtxOpen = L"Open…";
inline constexpr const wchar_t* CtxCopyFullFilePath = L"Copy Full File Path";
inline constexpr const wchar_t* CtxRename = L"Rename…";
inline constexpr const wchar_t* CtxDelete = L"Delete";
inline constexpr const wchar_t* CtxReload = L"Reload";
inline constexpr const wchar_t* CtxOpenFolder = L"Open Containing Folder";
inline constexpr const wchar_t* CtxClose = L"Close";
inline constexpr const wchar_t* CtxCloseOther = L"Close Other";
inline constexpr const wchar_t* CtxCloseSelectedFmt = L"Close %d Selected Documents";
inline constexpr const wchar_t* CtxSaveSelectedFmt = L"Save %d Selected Documents";
inline constexpr const wchar_t* CtxCopyFullFilePaths = L"Copy Full File Paths";
inline constexpr const wchar_t* CtxMoveToOtherView = L"Move to Other View";
inline constexpr const wchar_t* CtxPrint = L"Print…";
inline constexpr const wchar_t* CtxSelectUntitled = L"Select Untitled Documents";
inline constexpr const wchar_t* CtxSortBy = L"Sort By";
inline constexpr const wchar_t* CtxUntitledFirst = L"Untitled Documents First";
inline constexpr const wchar_t* CtxClearHistory = L"Clear History";

// Sort orders (context menu and settings combo)
inline constexpr const wchar_t* SortName = L"Document Name";
inline constexpr const wchar_t* SortPath = L"Document Path";
inline constexpr const wchar_t* SortOpening = L"Opening Order";
inline constexpr const wchar_t* SortCustom = L"Custom Sorting";
inline constexpr const wchar_t* SortLastEdit = L"Last Edit";
inline constexpr const wchar_t* SortTab = L"Tab Order";

// Settings dialog
inline constexpr const wchar_t* SettingsTitle = L"Document Pane Settings";
inline constexpr const wchar_t* SetShading = L"Background shading";
inline constexpr const wchar_t* SetViewedShade = L"Viewed documents' colour:";
inline constexpr const wchar_t* SetModifiedShade = L"Modified documents' colour:";
inline constexpr const wchar_t* SetResetColors = L"Default colours";
inline constexpr const wchar_t* SetSortBy = L"Sort by:";
inline constexpr const wchar_t* SetUntitledFirst = L"Untitled documents first";
inline constexpr const wchar_t* SetShowToolbar = L"Show toolbar";
inline constexpr const wchar_t* SetCloseButton = L"Show close button on hovering";
inline constexpr const wchar_t* SetMiddleClick = L"Middle click to close documents";
inline constexpr const wchar_t* SetBehaviour = L"List";
inline constexpr const wchar_t* ButtonOk = L"OK";
inline constexpr const wchar_t* ButtonCancel = L"Cancel";
inline constexpr const wchar_t* ButtonApply = L"Apply";

// Close Untitled dialog
inline constexpr const wchar_t* CloseUntitledTitle = L"Close Untitled Documents";
inline constexpr const wchar_t* CloseUntitledText =
	L"The following untitled documents contain text. Do you want to save them before closing?";

// Close Selected (several documents with unsaved changes)
inline constexpr const wchar_t* CloseSelectedTitle = L"Close Selected Documents";
inline constexpr const wchar_t* CloseSelectedText =
	L"The following documents have unsaved changes. Do you want to save them before closing?";
inline constexpr const wchar_t* ButtonSave = L"Save…";
inline constexpr const wchar_t* ButtonDiscard = L"Discard";

// About dialog
inline constexpr const wchar_t* AboutTitle = L"About Document Pane";
inline constexpr const wchar_t* AboutText =
	L"A panel with all open documents for Notepad++.\r\n\r\n"
	L"Copyright © 2026 Document Pane contributors.\r\n"
	L"Licensed under the GNU General Public License v3.0 or later.";
inline constexpr const wchar_t* AboutSourceLabel = L"Source code:";

// Errors
inline constexpr const wchar_t* ErrOpenFolder = L"The folder could not be opened.";

} // namespace dp::str
