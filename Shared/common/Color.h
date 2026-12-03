// Shared code for the Notepad++ plugins in this repository
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "Types.h"

namespace dp {

// Linear mix per channel, rounded to the nearest integer: a + (b - a) * t.
Color mixColors(Color a, Color b, double t);
// 50 % mix with integer division per channel: (a + b) / 2. Used for the
// default shade colours (gives #CDACDA for #9B59B6 on white).
Color mixHalf(Color a, Color b);

} // namespace dp
