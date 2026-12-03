// Shared code for the Notepad++ plugins in this repository
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "Color.h"

#include <cmath>

namespace dp {


static int mixChannel(int a, int b, double t)
{
	return static_cast<int>(std::lround(a + (b - a) * t));
}

Color mixColors(Color a, Color b, double t)
{
	if (t <= 0.0)
		return a;
	if (t >= 1.0)
		return b;
	return makeColor(mixChannel(colorRed(a), colorRed(b), t), mixChannel(colorGreen(a), colorGreen(b), t),
	                 mixChannel(colorBlue(a), colorBlue(b), t));
}

Color mixHalf(Color a, Color b)
{
	return makeColor((colorRed(a) + colorRed(b)) / 2, (colorGreen(a) + colorGreen(b)) / 2,
	                 (colorBlue(a) + colorBlue(b)) / 2);
}

} // namespace dp
