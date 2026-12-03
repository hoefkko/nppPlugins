// Shared code for the Notepad++ plugins in this repository (Document Pane, Command Palette)
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Basic types shared by the core (UI-free) part of the plugin.

#pragma once

#include <cstdint>

namespace dp {

// A Notepad++ buffer ID. Notepad++ hands these out as pointers (UINT_PTR).
using DocId = std::uintptr_t;
constexpr DocId kNoDoc = 0;

// A colour in the Win32 COLORREF layout: 0x00BBGGRR.
using Color = std::uint32_t;

constexpr Color makeColor(int r, int g, int b) noexcept
{
	return static_cast<Color>(r & 0xFF) | (static_cast<Color>(g & 0xFF) << 8) | (static_cast<Color>(b & 0xFF) << 16);
}
constexpr int colorRed(Color c) noexcept { return static_cast<int>(c & 0xFF); }
constexpr int colorGreen(Color c) noexcept { return static_cast<int>((c >> 8) & 0xFF); }
constexpr int colorBlue(Color c) noexcept { return static_cast<int>((c >> 16) & 0xFF); }

} // namespace dp
