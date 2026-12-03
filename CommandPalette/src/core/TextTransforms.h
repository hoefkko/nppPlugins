// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The text transforms of /t, on UTF-8 text. Upper and lower case are done in
// the plugin with Windows' own case mapping.

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dp::palette::transform {

bool isValidUtf8(std::string_view s);

std::string base64Encode(std::string_view bytes);
// Accepts whitespace and line breaks, the URL-safe alphabet (- and _) and
// missing padding. Empty optional for anything else.
std::optional<std::string> base64Decode(std::string_view text);

// Percent-encodes every byte except A-Z a-z 0-9 - _ . ~ (like
// encodeURIComponent).
std::string urlEncode(std::string_view utf8);
// %XX becomes the byte; invalid % sequences and '+' stay as they are.
std::string urlDecode(std::string_view text);

// Re-indents (pretty) or compacts JSON without changing any value: numbers
// and strings are copied as written. Empty optional if the text is not
// JSON (unbalanced brackets, an unterminated string, unknown words, two
// values without a comma).
std::optional<std::string> formatJson(std::string_view text, bool pretty, std::string_view indent,
                                      std::string_view eol);

// Lines are split at \r\n, \n and \r and joined with `eol`. A line break at
// the end of the text stays at the end.
std::vector<std::string_view> splitLines(std::string_view text, bool* endsWithBreak = nullptr);
// Natural order: case-insensitive for A-Z, digit runs compared as numbers
// ("file2" before "file10"); ties broken by the bytes.
int naturalCompare(std::string_view a, std::string_view b);
std::string sortLines(std::string_view text, std::string_view eol, bool descending);
// Keeps the first of equal lines, in their order.
std::string removeDuplicateLines(std::string_view text, std::string_view eol);

} // namespace dp::palette::transform
