// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Settings: load/save of DocumentPane.ini in Notepad++'s plugin config folder.

#pragma once

#include "DocumentSorter.h"
#include "Types.h"

#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace dp {

// The default tint of viewed documents is a 50 % mix of this purple with the
// actual list background (see Settings::effectiveViewShade).
constexpr Color kViewShadeBase = makeColor(0x9B, 0x59, 0xB6);

// The edit bar is narrow, so its default is a full colour instead of a mix, a
// darker blue on a light list.
constexpr Color kEditBarOnDark = makeColor(0x3D, 0xAE, 0xE9);
constexpr Color kEditBarOnLight = makeColor(0x1A, 0x86, 0xD0);

struct Settings
{
	// Background shading
	bool shadingEnabled = true;
	std::optional<Color> viewShade; // nullopt = default (computed from the background)
	std::optional<Color> editShade;

	// Sorting
	SortOptions sort;

	// Panel
	bool showToolbar = true;
	bool closeButtonOnHover = false;
	bool middleClickCloses = false;
	bool panelVisible = false;

	// State
	std::vector<std::wstring> customOrder; // keys (full path, or name for untitled)
	std::vector<std::wstring> viewHistory; // keys, most recent first
	std::vector<std::wstring> editHistory;
	// When documents with unsaved changes were last edited: their file does not tell.
	std::vector<std::pair<FileTime, std::wstring>> editTimes;

	Color effectiveViewShade(Color listBackground) const { return viewShade.value_or(mixHalf(listBackground, kViewShadeBase)); }
	Color effectiveEditBar(Color listBackground) const;

	bool load(const std::filesystem::path& file);
	bool save(const std::filesystem::path& file) const;

	// Exposed for tests.
	static std::wstring colorToString(Color c);
	static std::optional<Color> colorFromString(const std::wstring& s);

private:
	static Color mixHalf(Color a, Color b);
};

} // namespace dp
