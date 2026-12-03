// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "Palette.h"

#include "PaletteDlg.h"
#include "Strings.h"
#include "resource.h"

#include "IniFile.h"
#include "Scintilla.h"

#include <algorithm>
#include <cwchar>

namespace dp::palette {

namespace {

void cmdPalette() { Palette::instance().show(L""); }
void cmdDocuments() { Palette::instance().show(L"/d "); }
void cmdGoToLine() { Palette::instance().show(L":"); }
void cmdSearch() { Palette::instance().show(L"/g "); }
void cmdFiles() { Palette::instance().show(L"/f "); }
void cmdTransform() { Palette::instance().show(L"/t "); }
void cmdAbout() { Palette::instance().showAbout(); }

void setItem(FuncItem& item, const wchar_t* name, PFUNCPLUGINCMD fn)
{
	wcsncpy_s(item._itemName, name, _TRUNCATE);
	item._pFunc = fn;
	item._init2Check = false;
	item._pShKey = nullptr;
}

constexpr const wchar_t* kSectionUsage = L"Usage";
constexpr const wchar_t* kSectionSessions = L"Sessions";

} // namespace

Palette& Palette::instance()
{
	static Palette p;
	return p;
}

Palette::Palette() : _icons(nullptr)
{
	setItem(_funcItems[kCmdPalette], str::MenuPalette, cmdPalette);
	setItem(_funcItems[kCmdDocuments], str::MenuDocuments, cmdDocuments);
	setItem(_funcItems[kCmdGoToLine], str::MenuGoToLine, cmdGoToLine);
	setItem(_funcItems[kCmdSearch], str::MenuSearch, cmdSearch);
	setItem(_funcItems[kCmdFiles], str::MenuFiles, cmdFiles);
	setItem(_funcItems[kCmdTransform], str::MenuTransform, cmdTransform);
	setItem(_funcItems[kCmdSeparator], L"", nullptr);
	setItem(_funcItems[kCmdAbout], str::MenuAbout, cmdAbout);
}

Palette::~Palette() = default;

void Palette::setInfo(const NppData& data)
{
	_api.init(data);
}

FuncItem* Palette::funcItems(int* count)
{
	*count = kCmdCount;
	return _funcItems;
}

void Palette::notify(SCNotification* n)
{
	if (!n || n->nmhdr.hwndFrom != _api.npp())
		return;
	switch (n->nmhdr.code)
	{
		case NPPN_READY:
			_ready = true;
			loadSettings();
			break;
		case NPPN_BEFORESHUTDOWN:
			if (_dlg)
				_dlg->close();
			saveSettings();
			break;
		case NPPN_SHUTDOWN:
			if (_dlg)
				_dlg->close();
			saveSettings();
			_ready = false;
			break;
		default:
			break;
	}
}

std::filesystem::path Palette::settingsFile() const
{
	return std::filesystem::path(_api.pluginsConfigDir()) / L"CommandPalette.ini";
}

void Palette::loadSettings()
{
	IniFile ini;
	ini.load(settingsFile());
	_usage.deserialize(ini.getList(kSectionUsage));
	_sessions = ini.getList(kSectionSessions);
	_settingsLoaded = true;
}

void Palette::saveSettings()
{
	if (!_settingsLoaded)
		return; // never overwrite a file we did not read
	IniFile ini;
	ini.load(settingsFile()); // keep anything else in it
	ini.setList(kSectionUsage, _usage.serialize());
	ini.setList(kSectionSessions, _sessions);
	ini.save(settingsFile());
}

void Palette::rememberSession(const std::wstring& path)
{
	if (path.empty())
		return;
	auto same = [&](const std::wstring& s) { return ::CompareStringOrdinal(s.c_str(), -1, path.c_str(), -1, TRUE) == CSTR_EQUAL; };
	_sessions.erase(std::remove_if(_sessions.begin(), _sessions.end(), same), _sessions.end());
	_sessions.insert(_sessions.begin(), path);
	if (_sessions.size() > 30)
		_sessions.resize(30);
	saveSettings();
}

void Palette::show(const std::wstring& initialText)
{
	if (!_ready)
		return;
	if (!_dlg)
		_dlg = std::make_unique<PaletteDlg>(*this);
	// Fresh snapshots for this opening (they do not change while it is open).
	_menu.reset();
	_docs.reset();
	_sessionRows.reset();
	_transformSource.reset();
	_filesDir.clear();
	_fileEntries.clear();
	_preview = PreviewState{};
	_grep.reset();
	_dlg->show(initialText);
}

std::vector<Item> Palette::query(const std::wstring& text)
{
	const Query q = parseQuery(text);
	if (q.mode != Mode::Grep)
		_grep.reset(); // left /g: stop its search
	std::vector<Item> out;
	switch (q.mode)
	{
		case Mode::Actions: actions(q, out); break;
		case Mode::Documents: documents(q, out); break;
		case Mode::GoTo: goTo(q, out); break;
		case Mode::Files: files(q, out); break;
		case Mode::Transform: transforms(q, out); break;
		case Mode::Language: languages(q, out); break;
		case Mode::Session: sessions(q, out); break;
		case Mode::Bookmark: bookmarks(q, out); break;
		case Mode::Grep: grep(q, out); break;
		case Mode::Recent: recentFiles(q, out); break;
		case Mode::Help: help(q, out); break;
	}
	if (out.empty())
	{
		Item none;
		none.text = str::NoMatches;
		none.disabled = true;
		out.push_back(std::move(none));
	}
	return out;
}

void Palette::execute(const Item& item)
{
	if (!item.usageKey.empty())
	{
		_usage.record(item.usageKey);
		saveSettings();
	}
	if (item.run)
		item.run();
}

HICON Palette::iconFor(const Item& item, int size)
{
	const bool dark = _api.isDarkMode();
	auto themed = [&](int light, int darkId) { return _icons.resourceIcon(dark ? darkId : light, size); };
	switch (item.icon)
	{
		case IconKind::None: return nullptr;
		case IconKind::Action: return themed(IDI_CP_ACTION_L, IDI_CP_ACTION_D);
		case IconKind::Documents: return themed(IDI_CP_DOCUMENTS_L, IDI_CP_DOCUMENTS_D);
		case IconKind::Folder: return themed(IDI_CP_FOLDER_L, IDI_CP_FOLDER_D);
		case IconKind::Transform: return themed(IDI_CP_TRANSFORM_L, IDI_CP_TRANSFORM_D);
		case IconKind::GoTo: return themed(IDI_CP_GOTO_L, IDI_CP_GOTO_D);
		case IconKind::Language: return themed(IDI_CP_LANGUAGE_L, IDI_CP_LANGUAGE_D);
		case IconKind::Session: return themed(IDI_CP_SESSION_L, IDI_CP_SESSION_D);
		case IconKind::Bookmark: return themed(IDI_CP_BOOKMARK_L, IDI_CP_BOOKMARK_D);
		case IconKind::Search: return themed(IDI_CP_SEARCH_L, IDI_CP_SEARCH_D);
		case IconKind::Recent: return themed(IDI_CP_RECENT_L, IDI_CP_RECENT_D);
		case IconKind::Help: return themed(IDI_CP_HELP_L, IDI_CP_HELP_D);
		case IconKind::FileType: return _icons.fileTypeIcon(item.iconFile, size);
		case IconKind::Modified: return _icons.resourceIcon(IDI_CP_MODIFIED, size);
		case IconKind::ReadOnly: return _icons.resourceIcon(IDI_CP_READONLY, size);
		case IconKind::Untitled: return _icons.resourceIcon(IDI_CP_UNTITLED, size);
	}
	return nullptr;
}

void Palette::preview(const Item& item)
{
	if (!item.preview)
	{
		endPreview(true);
		return;
	}
	if (!_preview.active)
	{
		PreviewState& s = _preview;
		s.sci = _api.currentScintilla();
		s.buffer = _api.currentBuffer();
		auto get = [&](UINT msg, WPARAM w = 0) { return static_cast<long long>(::SendMessageW(s.sci, msg, w, 0)); };
		s.anchor = get(SCI_GETANCHOR);
		s.caret = get(SCI_GETCURRENTPOS);
		s.firstLine = get(SCI_GETFIRSTVISIBLELINE);
		s.xOffset = get(SCI_GETXOFFSET);
		s.multi = get(SCI_GETSELECTIONS) > 1 || get(SCI_SELECTIONISRECTANGLE) != 0;
		s.active = true;
	}
	item.preview();
}

void Palette::endPreview(bool restore)
{
	if (!_preview.active)
		return;
	const PreviewState s = _preview;
	_preview = PreviewState{};
	// Only when the same document is still shown in the same view.
	if (!restore || !::IsWindow(s.sci) || _api.currentScintilla() != s.sci || _api.currentBuffer() != s.buffer)
		return;
	if (!s.multi)
		::SendMessageW(s.sci, SCI_SETSEL, static_cast<WPARAM>(s.anchor), static_cast<LPARAM>(s.caret));
	::SendMessageW(s.sci, SCI_SETFIRSTVISIBLELINE, static_cast<WPARAM>(s.firstLine), 0);
	::SendMessageW(s.sci, SCI_SETXOFFSET, static_cast<WPARAM>(s.xOffset), 0);
}

void Palette::previewRange(long long line0, long long selStart, long long selEnd)
{
	const HWND sci = _preview.sci ? _preview.sci : _api.currentScintilla();
	::SendMessageW(sci, SCI_ENSUREVISIBLE, static_cast<WPARAM>(line0), 0);
	if (_preview.multi)
	{
		// Keep the user's selections: only scroll the line into the middle.
		const auto visible = static_cast<long long>(::SendMessageW(sci, SCI_VISIBLEFROMDOCLINE, static_cast<WPARAM>(line0), 0));
		const auto onScreen = static_cast<long long>(::SendMessageW(sci, SCI_LINESONSCREEN, 0, 0));
		const long long first = std::max<long long>(0, visible - onScreen / 2);
		::SendMessageW(sci, SCI_SETFIRSTVISIBLELINE, static_cast<WPARAM>(first), 0);
		return;
	}
	::SendMessageW(sci, SCI_SETSEL, static_cast<WPARAM>(selStart), static_cast<LPARAM>(selEnd));
	::SendMessageW(sci, SCI_VERTICALCENTRECARET, 0, 0);
}

void Palette::showAbout()
{
	wchar_t text[1024];
	::swprintf_s(text, str::AboutTextFmt, str::Version, str::SourceUrl);
	::MessageBoxW(_api.npp(), text, str::AboutTitle, MB_OK | MB_ICONINFORMATION);
}

} // namespace dp::palette
