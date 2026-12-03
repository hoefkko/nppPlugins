// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "Collator.h"
#include "StringUtil.h"

#include <cstdint>
#include <cwctype>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace dp {

int Collator::compare(std::wstring_view a, std::wstring_view b) const
{
	const std::string ka = sortKey(a);
	const std::string kb = sortKey(b);
	const int c = ka.compare(kb);
	return c < 0 ? -1 : (c > 0 ? 1 : 0);
}

// Key layout, per element:
//   punctuation/space : 0x01, code unit (3 bytes, big endian)
//   digit run         : 0x02, number of significant digits (2 bytes), digits
//   other characters  : 0x03, folded code unit (3 bytes, big endian)
// so punctuation < numbers < letters, numbers compare by value, and letters
// compare case-insensitively. A shorter string that is a prefix sorts first.
std::string PortableNaturalCollator::sortKey(std::wstring_view s) const
{
	const std::wstring folded = foldCase(s);
	std::string key;
	key.reserve(folded.size() * 4);
	size_t i = 0;
	while (i < folded.size())
	{
		const wchar_t c = folded[i];
		if (c >= L'0' && c <= L'9')
		{
			size_t j = i;
			while (j < folded.size() && folded[j] >= L'0' && folded[j] <= L'9')
				++j;
			size_t start = i;
			while (start + 1 < j && folded[start] == L'0')
				++start;
			const size_t digits = j - start;
			key += '\x02';
			key += static_cast<char>((digits >> 8) & 0xFF);
			key += static_cast<char>(digits & 0xFF);
			for (size_t k = start; k < j; ++k)
				key += static_cast<char>(folded[k]);
			i = j;
			continue;
		}
		const auto u = static_cast<std::uint32_t>(c);
		const bool alnum = std::iswalnum(static_cast<std::wint_t>(c)) != 0 || u >= 0x80;
		key += alnum ? '\x03' : '\x01';
		key += static_cast<char>((u >> 16) & 0xFF);
		key += static_cast<char>((u >> 8) & 0xFF);
		key += static_cast<char>(u & 0xFF);
		++i;
	}
	return key;
}

#ifdef _WIN32
std::string WindowsCollator::sortKey(std::wstring_view s) const
{
	constexpr DWORD flags = LCMAP_SORTKEY | LINGUISTIC_IGNORECASE | SORT_DIGITSASNUMBERS;
	if (s.empty())
		return std::string();
	const int len = static_cast<int>(s.size());
	int needed = ::LCMapStringEx(LOCALE_NAME_USER_DEFAULT, flags, s.data(), len, nullptr, 0, nullptr, nullptr, 0);
	if (needed <= 0)
		return PortableNaturalCollator().sortKey(s);
	std::string key(static_cast<size_t>(needed), '\0');
	needed = ::LCMapStringEx(LOCALE_NAME_USER_DEFAULT, flags, s.data(), len,
	                         reinterpret_cast<LPWSTR>(key.data()), needed, nullptr, nullptr, 0);
	if (needed <= 0)
		return PortableNaturalCollator().sortKey(s);
	key.resize(static_cast<size_t>(needed));
	// The key ends with a 0 byte; drop it so that prefixes sort first.
	while (!key.empty() && key.back() == '\0')
		key.pop_back();
	return key;
}
#endif

std::unique_ptr<Collator> makeDefaultCollator()
{
#ifdef _WIN32
	return std::make_unique<WindowsCollator>();
#else
	return std::make_unique<PortableNaturalCollator>();
#endif
}

} // namespace dp
