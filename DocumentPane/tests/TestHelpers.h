// Document Pane plugin for Notepad++ - unit tests
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/Collator.h"
#include "core/DocumentList.h"
#include "core/DocumentModel.h"

#include <memory>
#include <string>
#include <vector>

namespace dp::test {

// A model with the platform's collator (CompareStringEx-equivalent sort keys on
// Windows, the portable natural collator elsewhere).
struct Fixture
{
	std::unique_ptr<Collator> collator = makeDefaultCollator();
	DocumentModel model{ *collator };
	DocumentList list{ model };

	DocId open(DocId id, const std::wstring& path)
	{
		model.add(id, path);
		return id;
	}

	std::vector<std::wstring> names(const SortOptions& o)
	{
		list.setSortOptions(o);
		list.rebuild();
		std::vector<std::wstring> out;
		for (DocId id : list.rows())
			out.push_back(model.find(id)->displayName);
		return out;
	}
};

inline std::vector<std::wstring> W(std::initializer_list<const wchar_t*> l)
{
	std::vector<std::wstring> v;
	for (auto* s : l)
		v.emplace_back(s);
	return v;
}

} // namespace dp::test
