// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What each mode of the palette lists, and what Enter does with it.

#include "Palette.h"

#include "Strings.h"

#include "core/Matcher.h"
#include "core/MenuText.h"
#include "core/PathQuery.h"
#include "core/TextTransforms.h"

#include "DocumentPaneInterop.h"
#include "StringUtil.h"

#include "Scintilla.h"
#include "menuCmdID.h"

#include <commdlg.h>
#include <shlwapi.h>

#include <algorithm>
#include <chrono>
#include <cwchar>
#include <filesystem>
#include <set>

namespace dp::palette {

namespace {

constexpr int kRecentFileCount = 30;   // Notepad++'s NB_MAX_LRF_FILE
constexpr int kMaxGrepLines = 1000;
constexpr std::chrono::milliseconds kGrepSlice{ 15 }; // /g: time per step, then the popup gets a turn
constexpr long long kGrepSliceBytes = 1024 * 1024; // /g: bytes per search call
constexpr int kMaxPreviewBytes = 400;  // of one line's text
constexpr size_t kMaxSessionScan = 100; // *.xml files per folder
constexpr size_t kMaxFolderEntries = 5000; // /f: entries listed from one folder
constexpr long long kMaxEagerTransform = 1024 * 1024; // /t: bytes worked on while listing

bool isRecentFileId(UINT id)
{
	return id >= IDM_FILEMENU_LASTONE + 1 && id <= IDM_FILEMENU_LASTONE + kRecentFileCount;
}

bool isWindowListId(UINT id)
{
	return id >= IDM_WINDOW_MRU_FIRST && id <= IDM_WINDOW_MRU_LIMIT;
}

// Encoding › Character sets: some 50 code pages ("OEM 863 : French") that
// would crowd the results. By command ID, so it works in every UI language.
bool isCharacterSetId(UINT id)
{
	return id >= IDM_FORMAT_ENCODE && id <= IDM_FORMAT_ENCODE_END;
}

bool isUserLanguageId(UINT id)
{
	return id > IDM_LANG_USER && id <= IDM_LANG_USER_LIMIT;
}

bool isLanguageId(UINT id)
{
	return (id >= IDM_LANG_C && id <= IDM_LANG_EXTERNAL_LIMIT) || isUserLanguageId(id);
}

std::wstring format(const wchar_t* fmt, long long a)
{
	wchar_t buf[256];
	::swprintf_s(buf, fmt, a);
	return buf;
}

std::wstring format(const wchar_t* fmt, long long a, long long b)
{
	wchar_t buf[256];
	::swprintf_s(buf, fmt, a, b);
	return buf;
}

// Fills the item's score and highlighted characters from a match; false if
// it does not match.
bool applyMatch(const Matcher& m, Item& it)
{
	MatchResult r = m.match(it.text, it.detail);
	if (!r.matched())
		return false;
	it.score = r.score;
	it.textHits = std::move(r.textHits);
	it.detailHits = std::move(r.detailHits);
	return true;
}

// Highlights every place where `needle` occurs in the item's text (/g).
void highlightAll(Item& it, const std::wstring& needle)
{
	const std::wstring t = foldCase(it.text);
	const std::wstring n = foldCase(needle);
	if (n.empty() || t.size() != it.text.size())
		return;
	for (size_t pos = t.find(n); pos != std::wstring::npos; pos = t.find(n, pos + n.size()))
		for (size_t k = 0; k < n.size(); ++k)
			it.textHits.push_back(static_cast<int>(pos + k));
}

// Commands used before move up a little. Not for a single letter: "o"
// matches so much that the shortest names ("Open...") should come first.
int usageNudge(const Matcher& m, int bonus)
{
	return m.letters() >= 2 ? bonus / 4 : 0;
}

// Notepad++ keeps the Edit › On Selection commands enabled without a
// selection, but they do nothing useful then.
bool needsSelection(UINT id)
{
	switch (id)
	{
		case IDM_EDIT_OPENSELECTEDFILETOEDIT:
		case IDM_EDIT_OPENSELECTEDFILEFOLDERINEXPLORER:
		case IDM_EDIT_SEARCHONINTERNET:
		case IDM_EDIT_REDACT_SELECTION:
			return true;
		default:
			return false;
	}
}

// Sorts by score (higher first), then by the original order.
void sortItems(std::vector<Item>& items)
{
	std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
		if (a.score != b.score)
			return a.score > b.score;
		return a.order < b.order;
	});
}

void postCommand(HWND npp, UINT id)
{
	::PostMessageW(npp, WM_COMMAND, id, 0);
}

void collectMenu(HMENU menu, const std::wstring& path, std::vector<MenuEntry>& out, int depth)
{
	const int count = ::GetMenuItemCount(menu);
	for (int i = 0; i < count; ++i)
	{
		wchar_t buf[512] = {};
		MENUITEMINFOW mii{};
		mii.cbSize = sizeof(mii);
		mii.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID | MIIM_SUBMENU | MIIM_STRING;
		mii.dwTypeData = buf;
		mii.cch = static_cast<UINT>(std::size(buf));
		if (!::GetMenuItemInfoW(menu, static_cast<UINT>(i), TRUE, &mii))
			continue;
		if ((mii.fType & MFT_SEPARATOR) || buf[0] == L'\0')
			continue;
		const MenuText t = splitMenuText(buf);
		if (t.name.empty())
			continue;
		if (mii.hSubMenu)
		{
			if (depth < 8)
				collectMenu(mii.hSubMenu, path.empty() ? t.name : path + str::Breadcrumb + t.name, out, depth + 1);
			continue;
		}
		if (path.empty())
			continue; // buttons on the menu bar itself
		if (mii.fState & MFS_DISABLED)
			continue;
		MenuEntry e;
		e.name = t.name;
		e.shortcut = t.shortcut;
		e.path = path;
		e.id = mii.wID;
		e.checked = (mii.fState & MFS_CHECKED) != 0;
		out.push_back(std::move(e));
	}
}

UINT documentCodePage(const NppApi& api)
{
	const auto cp = static_cast<UINT>(api.sciCurrent(SCI_GETCODEPAGE));
	return cp == 0 ? CP_ACP : cp;
}

std::wstring decode(const std::string& bytes, UINT cp)
{
	if (bytes.empty())
		return std::wstring();
	const int n = ::MultiByteToWideChar(cp, 0, bytes.data(), static_cast<int>(bytes.size()), nullptr, 0);
	std::wstring out(static_cast<size_t>(n), L'\0');
	::MultiByteToWideChar(cp, 0, bytes.data(), static_cast<int>(bytes.size()), out.data(), n);
	return out;
}

std::string encode(const std::wstring& text, UINT cp)
{
	if (text.empty())
		return std::string();
	const int n = ::WideCharToMultiByte(cp, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
	std::string out(static_cast<size_t>(n), '\0');
	::WideCharToMultiByte(cp, 0, text.data(), static_cast<int>(text.size()), out.data(), n, nullptr, nullptr);
	return out;
}

// The text of a line (0-based) for showing in a row: without the line end,
// trimmed, at most kMaxPreviewBytes long.
std::wstring linePreview(const NppApi& api, Sci_Position line, UINT cp)
{
	const auto start = static_cast<Sci_Position>(api.sciCurrent(SCI_POSITIONFROMLINE, static_cast<WPARAM>(line)));
	const auto end = static_cast<Sci_Position>(api.sciCurrent(SCI_GETLINEENDPOSITION, static_cast<WPARAM>(line)));
	if (start < 0 || end <= start)
		return std::wstring();
	const Sci_Position stop = std::min<Sci_Position>(end, start + kMaxPreviewBytes);
	std::string bytes(static_cast<size_t>(stop - start) + 1, '\0');
	Sci_TextRangeFull tr{};
	tr.chrg.cpMin = start;
	tr.chrg.cpMax = stop;
	tr.lpstrText = bytes.data();
	api.sciCurrent(SCI_GETTEXTRANGEFULL, 0, reinterpret_cast<LPARAM>(&tr));
	bytes.resize(static_cast<size_t>(stop - start));
	std::wstring text = decode(bytes, cp);
	for (auto& c : text)
		if (c == L'\t')
			c = L' ';
	const size_t a = text.find_first_not_of(L' ');
	if (a == std::wstring::npos)
		return std::wstring();
	const size_t b = text.find_last_not_of(L' ');
	text = text.substr(a, b - a + 1);
	if (stop < end)
		text += L"…";
	return text;
}

std::wstring fileDialog(HWND owner, bool save)
{
	wchar_t file[32768] = {};
	OPENFILENAMEW ofn{};
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = owner;
	ofn.lpstrFilter = str::SessionFilter;
	ofn.lpstrFile = file;
	ofn.nMaxFile = static_cast<DWORD>(std::size(file));
	ofn.lpstrDefExt = L"xml";
	ofn.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST);
	const BOOL ok = save ? ::GetSaveFileNameW(&ofn) : ::GetOpenFileNameW(&ofn);
	return ok ? std::wstring(file) : std::wstring();
}

// Document Pane's answer to kDpMsgGetDocuments.
struct DocCollector
{
	std::vector<DocRow>* rows;
};

void __cdecl onPaneDocument(void* context, const interop::DocumentInfo* d)
{
	if (!context || !d || d->structSize < sizeof(interop::DocumentInfo))
		return;
	auto* rows = static_cast<DocCollector*>(context)->rows;
	DocRow r;
	r.id = d->bufferId;
	r.displayName = d->displayName ? d->displayName : L"";
	r.fileName = d->fileName ? d->fileName : L"";
	r.folder = d->folder ? d->folder : L"";
	r.modified = (d->flags & interop::kDocModified) != 0;
	r.readOnly = (d->flags & interop::kDocReadOnly) != 0;
	r.untitled = (d->flags & interop::kDocUntitled) != 0;
	r.unavailable = (d->flags & interop::kDocUnavailable) != 0;
	r.active = (d->flags & interop::kDocActive) != 0;
	rows->push_back(std::move(r));
}

bool sendToDocumentPane(const NppApi& api, long msg, void* info)
{
	CommunicationInfo ci{ msg, L"CommandPalette.dll", info };
	return api.send(NPPM_MSGTOPLUGIN, reinterpret_cast<WPARAM>(interop::kDocumentPaneModule),
	                reinterpret_cast<LPARAM>(&ci)) != FALSE;
}

} // namespace

// ---------------------------------------------------------------------------
// Snapshots
// ---------------------------------------------------------------------------

const std::vector<MenuEntry>& Palette::menuSnapshot()
{
	if (!_menu)
	{
		_menu.emplace();
		if (auto menu = reinterpret_cast<HMENU>(_api.send(NPPM_GETMENUHANDLE, NPPMAINMENU, 0)))
			collectMenu(menu, std::wstring(), *_menu, 0);
	}
	return *_menu;
}

const std::vector<DocRow>& Palette::documentSnapshot()
{
	if (_docs)
		return *_docs;
	_docs.emplace();

	// Document Pane present: its order, names and state.
	DocCollector collector{ &*_docs };
	interop::DocumentEnumRequest req;
	req.context = &collector;
	req.onDocument = &onPaneDocument;
	_fromDocumentPane = sendToDocumentPane(_api, interop::kDpMsgGetDocuments, &req) && req.count > 0;
	if (_fromDocumentPane)
		return *_docs;
	_docs->clear();

	// Without it: Notepad++'s tabs, main view first.
	const DocId active = _api.currentBuffer();
	for (DocId id : _api.allBuffers())
	{
		const std::wstring path = _api.fullPath(id);
		DocRow r;
		r.id = id;
		r.untitled = isUntitledPath(path);
		r.fileName = std::wstring(fileNameOf(path));
		r.displayName = r.fileName;
		r.folder = r.untitled ? std::wstring() : std::wstring(folderOf(path));
		const TabIconStatus st = _api.tabIconStatus(id);
		r.modified = st == TabIconStatus::Unsaved;
		r.readOnly = st == TabIconStatus::ReadOnly;
		r.active = id == active;
		_docs->push_back(std::move(r));
	}
	return *_docs;
}

const std::vector<SessionRow>& Palette::sessionSnapshot()
{
	if (_sessionRows)
		return *_sessionRows;
	_sessionRows.emplace();
	std::set<std::wstring> seen; // folded paths
	auto add = [&](const std::wstring& path) {
		const std::wstring key = foldCase(path);
		if (!seen.insert(key).second)
			return;
		std::error_code ec;
		if (!std::filesystem::is_regular_file(path, ec))
			return;
		BOOL valid = FALSE;
		const auto files = static_cast<int>(_api.send(NPPM_GETNBSESSIONFILES, reinterpret_cast<WPARAM>(&valid),
		                                              reinterpret_cast<LPARAM>(path.c_str())));
		if (!valid)
			return;
		_sessionRows->push_back(SessionRow{ path, files });
	};
	for (const auto& s : _sessions)
		add(s);
	// Other sessions saved next to the known ones.
	std::set<std::wstring> folders;
	for (const auto& s : _sessions)
		folders.insert(std::filesystem::path(s).parent_path().wstring());
	for (const auto& folder : folders)
	{
		std::error_code ec;
		size_t scanned = 0;
		for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end && scanned < kMaxSessionScan;
		     it.increment(ec))
		{
			if (!it->is_regular_file(ec))
				continue;
			const auto& p = it->path();
			if (::CompareStringOrdinal(p.extension().c_str(), -1, L".xml", -1, TRUE) != CSTR_EQUAL)
				continue;
			++scanned;
			add(p.wstring());
		}
	}
	return *_sessionRows;
}

void Palette::activateDocument(std::uintptr_t id)
{
	interop::ActivateRequest req;
	req.bufferId = id;
	if (_fromDocumentPane && sendToDocumentPane(_api, interop::kDpMsgActivate, &req) && req.done)
		return;
	_api.activate(static_cast<DocId>(id));
	_api.focusEditor();
}

void Palette::goToPosition(long long line, long long column)
{
	const auto line0 = static_cast<WPARAM>(line - 1);
	_api.sciCurrent(SCI_ENSUREVISIBLE, line0);
	const LRESULT pos = column > 0 ? _api.sciCurrent(SCI_FINDCOLUMN, line0, static_cast<LPARAM>(column - 1))
	                               : _api.sciCurrent(SCI_POSITIONFROMLINE, line0);
	_api.sciCurrent(SCI_GOTOPOS, static_cast<WPARAM>(pos));
	_api.sciCurrent(SCI_VERTICALCENTRECARET);
	_api.focusEditor();
}

// ---------------------------------------------------------------------------
// Menu commands (no prefix)
// ---------------------------------------------------------------------------

void Palette::actions(const Query& q, std::vector<Item>& out)
{
	const Matcher m(q.text);
	const HWND npp = _api.npp();
	const bool noSelection = _api.sciCurrent(SCI_GETSELECTIONEMPTY) != 0;
	size_t order = 0;
	for (const auto& e : menuSnapshot())
	{
		if (isRecentFileId(e.id) || isWindowListId(e.id))
			continue; // listed by /r and /d
		if (isCharacterSetId(e.id))
			continue;
		if (noSelection && needsSelection(e.id))
			continue;
		Item it;
		it.text = e.name;
		it.detail = e.path;
		it.hint = e.shortcut;
		it.checked = e.checked;
		it.icon = IconKind::Action;
		it.usageKey = L"menu:" + e.path + str::Breadcrumb + e.name;
		if (!applyMatch(m, it))
			continue;
		const int bonus = _usage.bonus(it.usageKey);
		it.score = m.empty() ? bonus : it.score + usageNudge(m, bonus);
		it.order = order++;
		const UINT id = e.id;
		it.run = [npp, id] { postCommand(npp, id); };
		out.push_back(std::move(it));
	}
	if (!m.empty())
	{
		sortItems(out);
		return;
	}

	// Empty box: the commands used last on top, then all commands in menu order.
	constexpr size_t kRecent = 8;
	std::vector<std::pair<int, size_t>> recent; // recency rank, index
	for (size_t i = 0; i < out.size(); ++i)
	{
		const int rank = _usage.recencyRank(out[i].usageKey);
		if (rank >= 0)
			recent.emplace_back(rank, i);
	}
	if (recent.empty())
		return; // menu order
	std::sort(recent.begin(), recent.end());
	if (recent.size() > kRecent)
		recent.resize(kRecent);
	std::vector<bool> taken(out.size(), false);
	std::vector<Item> sorted;
	sorted.reserve(out.size() + 2);
	Item head;
	head.text = str::RecentlyUsed;
	head.header = true;
	head.disabled = true;
	sorted.push_back(head);
	for (const auto& [rank, i] : recent)
	{
		taken[i] = true;
		sorted.push_back(out[i]);
	}
	head.text = str::AllCommands;
	sorted.push_back(head);
	for (size_t i = 0; i < out.size(); ++i)
		if (!taken[i])
			sorted.push_back(std::move(out[i]));
	out = std::move(sorted);
}

// ---------------------------------------------------------------------------
// /d documents
// ---------------------------------------------------------------------------

void Palette::documents(const Query& q, std::vector<Item>& out)
{
	const Matcher m(q.text);
	size_t order = 0;
	for (const auto& d : documentSnapshot())
	{
		Item it;
		it.text = d.displayName;
		it.detail = d.folder;
		if (!applyMatch(m, it))
			continue;
		it.dim = d.unavailable;
		it.checked = d.active;
		if (d.modified)
			it.icon = IconKind::Modified;
		else if (d.readOnly)
			it.icon = IconKind::ReadOnly;
		else if (d.untitled)
			it.icon = IconKind::Untitled;
		else
		{
			it.icon = IconKind::FileType;
			it.iconFile = d.fileName;
		}
		it.order = order++;
		const auto id = d.id;
		it.run = [this, id] { activateDocument(id); };
		out.push_back(std::move(it));
	}
	sortItems(out);
}

// ---------------------------------------------------------------------------
// :line[:column]
// ---------------------------------------------------------------------------

void Palette::goTo(const Query& q, std::vector<Item>& out)
{
	const long long lines = _api.sciCurrent(SCI_GETLINECOUNT);
	Item it;
	it.icon = IconKind::GoTo;
	if (!q.goToValid)
	{
		it.text = str::GoToInvalid;
		it.disabled = true;
		out.push_back(std::move(it));
		return;
	}
	if (!q.hasLine)
	{
		const LRESULT pos = _api.sciCurrent(SCI_GETCURRENTPOS);
		const long long line = _api.sciCurrent(SCI_LINEFROMPOSITION, static_cast<WPARAM>(pos)) + 1;
		const long long col = _api.sciCurrent(SCI_GETCOLUMN, static_cast<WPARAM>(pos)) + 1;
		it.text = format(str::GoToCurrentFmt, line, col);
		it.detail = format(str::GoToCurrentDetailFmt, lines);
		it.run = [this] { _api.focusEditor(); };
		out.push_back(std::move(it));
		return;
	}
	if (q.line > lines)
	{
		it.text = format(str::GoToOutOfRangeFmt, lines);
		it.disabled = true;
		out.push_back(std::move(it));
		return;
	}
	it.text = q.hasColumn ? format(str::GoToLineColFmt, q.line, q.column) : format(str::GoToLineFmt, q.line);
	it.detail = linePreview(_api, static_cast<Sci_Position>(q.line - 1), documentCodePage(_api));
	const long long line = q.line;
	const long long column = q.hasColumn ? q.column : 0;
	it.run = [this, line, column] { goToPosition(line, column); };
	out.push_back(std::move(it));
}

// ---------------------------------------------------------------------------
// /l languages
// ---------------------------------------------------------------------------

void Palette::languages(const Query& q, std::vector<Item>& out)
{
	// The Language menu holds every language Notepad++ offers, including
	// user-defined ones, and checks the current one. Running its command is
	// exactly what choosing it in the menu does.
	const Matcher m(q.text);
	const HWND npp = _api.npp();
	size_t order = 0;
	std::set<UINT> seen;
	for (const auto& e : menuSnapshot())
	{
		if (!isLanguageId(e.id) || !seen.insert(e.id).second)
			continue;
		Item it;
		it.text = e.name;
		it.detail = isUserLanguageId(e.id) ? str::LanguageUser : std::wstring();
		it.hint = e.checked ? str::LanguageCurrent : std::wstring();
		it.checked = e.checked;
		it.icon = IconKind::Language;
		it.usageKey = L"lang:" + e.name;
		if (!applyMatch(m, it))
			continue;
		const int bonus = _usage.bonus(it.usageKey);
		it.score = m.empty() ? bonus : it.score + usageNudge(m, bonus);
		it.order = order++;
		const UINT id = e.id;
		it.run = [npp, id] { postCommand(npp, id); };
		out.push_back(std::move(it));
	}
	sortItems(out);
}

// ---------------------------------------------------------------------------
// /s sessions
// ---------------------------------------------------------------------------

void Palette::sessions(const Query& q, std::vector<Item>& out)
{
	// Notepad++ keeps no list of saved sessions: the palette remembers the
	// ones loaded or saved through it, and finds other sessions saved in the
	// same folders.
	const Matcher m(q.text);
	const HWND npp = _api.npp();
	size_t order = 0;
	const auto& rows = sessionSnapshot();
	if (rows.empty() && m.empty())
	{
		Item none;
		none.text = str::SessionNone;
		none.disabled = true;
		none.order = order++;
		out.push_back(std::move(none));
	}
	for (const auto& r : rows)
	{
		const std::filesystem::path p(r.path);
		Item it;
		it.text = p.stem().wstring();
		it.detail = p.parent_path().wstring();
		wchar_t files[64];
		::swprintf_s(files, str::SessionFilesFmt, r.files);
		it.hint = files;
		it.icon = IconKind::Session;
		if (!applyMatch(m, it))
			continue;
		it.order = order++;
		const std::wstring path = r.path;
		it.run = [this, npp, path] {
			::SendMessageW(npp, NPPM_LOADSESSION, 0, reinterpret_cast<LPARAM>(path.c_str()));
			rememberSession(path);
		};
		out.push_back(std::move(it));
	}

	Item load;
	load.text = str::SessionLoadFile;
	load.icon = IconKind::Session;
	const bool loadMatches = applyMatch(m, load);
	load.order = order++;
	load.run = [this, npp] {
		const std::wstring path = fileDialog(npp, false);
		if (path.empty())
			return;
		::SendMessageW(npp, NPPM_LOADSESSION, 0, reinterpret_cast<LPARAM>(path.c_str()));
		rememberSession(path);
	};
	if (loadMatches)
		out.push_back(std::move(load));

	Item save;
	save.text = str::SessionSaveCurrent;
	save.icon = IconKind::Session;
	const bool saveMatches = applyMatch(m, save);
	save.order = order++;
	save.run = [this, npp] {
		const std::wstring path = fileDialog(npp, true);
		if (path.empty())
			return;
		if (::SendMessageW(npp, NPPM_SAVECURRENTSESSION, 0, reinterpret_cast<LPARAM>(path.c_str())))
			rememberSession(path);
	};
	if (saveMatches)
		out.push_back(std::move(save));

	if (!m.empty())
		sortItems(out);
}

// ---------------------------------------------------------------------------
// /b bookmarks
// ---------------------------------------------------------------------------

void Palette::bookmarks(const Query& q, std::vector<Item>& out)
{
	// Notepad++'s bookmark marker is 20 (MARK_BOOKMARK); older versions used 24.
	// A marker Notepad++ has not defined still has the default symbol.
	const int marker = _api.sciCurrent(SCI_MARKERSYMBOLDEFINED, 20) != SC_MARK_CIRCLE ? 20 : 24;
	const Matcher m(q.text);
	const UINT cp = documentCodePage(_api);
	// Shift in the 64-bit type itself (MSVC C4334 warns about widening a 32-bit shift).
	const LPARAM mask = static_cast<LPARAM>(1) << marker;
	size_t order = 0;
	for (LRESULT line = _api.sciCurrent(SCI_MARKERNEXT, 0, mask); line >= 0;
	     line = _api.sciCurrent(SCI_MARKERNEXT, static_cast<WPARAM>(line + 1), mask))
	{
		Item it;
		it.text = linePreview(_api, static_cast<Sci_Position>(line), cp);
		if (it.text.empty())
			it.text = str::EmptyLine;
		it.hint = format(str::LineFmt, static_cast<long long>(line) + 1);
		it.icon = IconKind::Bookmark;
		if (!applyMatch(m, it))
		{
			// also by line number ("/b 120")
			if (m.score(it.hint) < 0)
				continue;
			it.score = 1;
		}
		it.order = order++;
		const long long l = static_cast<long long>(line) + 1;
		it.run = [this, l] { goToPosition(l, 0); };
		const auto lineStart = static_cast<long long>(_api.sciCurrent(SCI_POSITIONFROMLINE, static_cast<WPARAM>(line)));
		const long long line0 = static_cast<long long>(line);
		it.preview = [this, line0, lineStart] { previewRange(line0, lineStart, lineStart); };
		out.push_back(std::move(it));
	}
	if (out.empty() && m.empty())
	{
		Item none;
		none.text = str::BookmarkNone;
		none.icon = IconKind::Bookmark;
		none.disabled = true;
		out.push_back(std::move(none));
	}
	if (!m.empty())
		sortItems(out);
}

// ---------------------------------------------------------------------------
// /g search in the current document
// ---------------------------------------------------------------------------

void Palette::grep(const Query& q, std::vector<Item>& out)
{
	if (q.text.empty())
	{
		_grep.reset();
		Item info;
		info.text = str::GrepType;
		info.icon = IconKind::Search;
		info.disabled = true;
		out.push_back(std::move(info));
		return;
	}

	// A new search when the text changed; otherwise show what the steps
	// found so far (the popup calls grepStep() on a timer until done).
	const HWND sci = _api.currentScintilla();
	if (!_grep || _grep->query != q.text || _grep->sci != sci || _grep->buffer != _api.currentBuffer())
	{
		_grep.emplace();
		GrepState& g = *_grep;
		g.query = q.text;
		g.sci = sci;
		g.buffer = _api.currentBuffer();
		g.cp = documentCodePage(_api);
		g.needle = encode(q.text, g.cp);
		g.length = static_cast<long long>(_api.sciCurrent(SCI_GETLENGTH));
		g.done = g.needle.empty();
		grepStep(); // small files are done in this first step
	}
	const GrepState& g = *_grep;
	out.insert(out.end(), g.found.begin(), g.found.end());
	if (g.truncated)
	{
		Item more;
		more.text = format(str::GrepMoreFmt, kMaxGrepLines);
		more.disabled = true;
		out.push_back(std::move(more));
	}
	else if (!g.done)
	{
		Item busy;
		const long long percent = g.length > 0 ? g.next * 100 / g.length : 0;
		busy.text = format(str::GrepSearchingFmt, percent);
		busy.icon = IconKind::Search;
		busy.disabled = true;
		busy.dim = true;
		out.push_back(std::move(busy));
	}
}

bool Palette::grepPending() const noexcept
{
	return _grep && !_grep->done;
}

void Palette::grepStep()
{
	if (!_grep || _grep->done)
		return;
	GrepState& g = *_grep;
	if (!::IsWindow(g.sci) || _api.currentScintilla() != g.sci)
	{
		g.done = true;
		return;
	}
	auto sci = [&](UINT msg, WPARAM w = 0, LPARAM l = 0) { return ::SendMessageW(g.sci, msg, w, l); };

	// Plain text, case-insensitive. Keep the editor's target and flags.
	const LRESULT oldStart = sci(SCI_GETTARGETSTART);
	const LRESULT oldEnd = sci(SCI_GETTARGETEND);
	const LRESULT oldFlags = sci(SCI_GETSEARCHFLAGS);
	sci(SCI_SETSEARCHFLAGS, 0);

	// Search slices of the document until the time is up, so the popup
	// stays responsive and a new key press can start over.
	const auto deadline = std::chrono::steady_clock::now() + kGrepSlice;
	const auto overlap = static_cast<long long>(g.needle.size()) - 1;
	while (!g.done && std::chrono::steady_clock::now() < deadline)
	{
		if (g.next >= g.length)
		{
			g.done = true;
			break;
		}
		const long long sliceEnd = std::min(g.length, g.next + kGrepSliceBytes);
		// Let a match start in this slice and end in the next one.
		const long long searchEnd = std::min(g.length, sliceEnd + overlap);
		sci(SCI_SETTARGETRANGE, static_cast<WPARAM>(g.next), static_cast<LPARAM>(searchEnd));
		const LRESULT pos = sci(SCI_SEARCHINTARGET, g.needle.size(), reinterpret_cast<LPARAM>(g.needle.data()));
		if (pos < 0)
		{
			g.next = sliceEnd;
			continue;
		}
		if (static_cast<int>(g.found.size()) >= kMaxGrepLines)
		{
			g.truncated = true;
			g.done = true;
			break;
		}
		const LRESULT matchEnd = sci(SCI_GETTARGETEND);
		const LRESULT line = sci(SCI_LINEFROMPOSITION, static_cast<WPARAM>(pos));
		Item it;
		it.text = linePreview(_api, static_cast<Sci_Position>(line), g.cp);
		it.hint = format(str::LineFmt, static_cast<long long>(line) + 1);
		it.icon = IconKind::Search;
		highlightAll(it, g.query);
		const long long line0 = static_cast<long long>(line);
		const long long selStart = static_cast<long long>(pos);
		const long long selEnd = static_cast<long long>(matchEnd);
		it.order = g.found.size();
		it.preview = [this, line0, selStart, selEnd] { previewRange(line0, selStart, selEnd); };
		const HWND target = g.sci;
		it.run = [this, target, line0, selStart, selEnd] {
			::SendMessageW(target, SCI_ENSUREVISIBLE, static_cast<WPARAM>(line0), 0);
			::SendMessageW(target, SCI_SETSEL, static_cast<WPARAM>(selStart), static_cast<LPARAM>(selEnd));
			::SendMessageW(target, SCI_VERTICALCENTRECARET, 0, 0);
			_api.focusEditor();
		};
		g.found.push_back(std::move(it));
		// One row per line: continue on the next line.
		const auto nextLine = static_cast<long long>(sci(SCI_POSITIONFROMLINE, static_cast<WPARAM>(line + 1)));
		if (nextLine <= static_cast<long long>(pos))
			g.next = g.length; // last line
		else
			g.next = nextLine;
	}

	sci(SCI_SETSEARCHFLAGS, static_cast<WPARAM>(oldFlags));
	sci(SCI_SETTARGETRANGE, static_cast<WPARAM>(oldStart), oldEnd);
}

// ---------------------------------------------------------------------------
// /r recently closed files
// ---------------------------------------------------------------------------

void Palette::recentFiles(const Query& q, std::vector<Item>& out)
{
	// Notepad++'s own recent files list, as in its File menu (most recent
	// first). Opening runs the same menu command.
	const Matcher m(q.text);
	const HWND npp = _api.npp();
	size_t order = 0;
	for (const auto& e : menuSnapshot())
	{
		if (!isRecentFileId(e.id))
			continue;
		const std::wstring path = stripRecentFileNumber(e.name);
		Item it;
		it.text = std::wstring(fileNameOf(path));
		it.detail = std::wstring(folderOf(path));
		it.icon = IconKind::FileType;
		it.iconFile = it.text;
		if (!applyMatch(m, it))
			continue;
		it.order = order++;
		const UINT id = e.id;
		it.run = [npp, id] { postCommand(npp, id); };
		out.push_back(std::move(it));
	}
	if (out.empty() && m.empty())
	{
		Item none;
		none.text = str::RecentNone;
		none.icon = IconKind::Recent;
		none.disabled = true;
		out.push_back(std::move(none));
	}
	if (!m.empty())
		sortItems(out);
}

// ---------------------------------------------------------------------------
// /f files
// ---------------------------------------------------------------------------

namespace {

std::wstring formatSize(unsigned long long bytes)
{
	wchar_t buf[64];
	if (bytes < 1024)
		::swprintf_s(buf, str::SizeBytesFmt, static_cast<long long>(bytes));
	else if (bytes < 1024ull * 1024)
		::swprintf_s(buf, str::SizeKbFmt, static_cast<long long>((bytes + 1023) / 1024));
	else if (bytes < 1024ull * 1024 * 1024)
		::swprintf_s(buf, str::SizeMbFmt, static_cast<double>(bytes) / (1024.0 * 1024.0));
	else
		::swprintf_s(buf, str::SizeGbFmt, static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
	return buf;
}

std::wstring expandEnvironment(const std::wstring& text)
{
	if (text.find(L'%') == std::wstring::npos)
		return text;
	const DWORD n = ::ExpandEnvironmentStringsW(text.c_str(), nullptr, 0);
	if (n == 0)
		return text;
	std::wstring out(n, L'\0');
	::ExpandEnvironmentStringsW(text.c_str(), out.data(), n);
	out.resize(n - 1);
	return out;
}

} // namespace

std::wstring Palette::filesBaseFolder() const
{
	const std::wstring path = _api.fullPath(_api.currentBuffer());
	if (!path.empty() && !isUntitledPath(path))
	{
		const std::wstring folder(folderOf(path));
		if (!folder.empty())
			return folder;
	}
	// A new document has no folder: use the current directory.
	wchar_t buf[MAX_PATH * 4] = {};
	const DWORD n = ::GetCurrentDirectoryW(static_cast<DWORD>(std::size(buf)), buf);
	return n > 0 && n < std::size(buf) ? std::wstring(buf, n) : std::wstring();
}

void Palette::files(const Query& q, std::vector<Item>& out)
{
	namespace fs = std::filesystem;
	const PathQuery pq = splitPathQuery(expandEnvironment(q.text));
	const std::wstring base = filesBaseFolder();
	fs::path dir;
	if (pq.dir.empty())
		dir = fs::path(base);
	else if (isAbsolutePath(pq.dir) || base.empty())
		dir = fs::path(pq.dir);
	else
		dir = fs::path(base) / pq.dir;
	dir = dir.lexically_normal();
	std::wstring dirText = dir.wstring();
	if (dirText.size() > 3 && (dirText.back() == L'\\' || dirText.back() == L'/'))
		dirText.pop_back();

	if (dirText != _filesDir)
	{
		_filesDir = dirText;
		_fileEntries.clear();
		_filesDirOk = false;
		WIN32_FIND_DATAW fd{};
		const std::wstring pattern = (fs::path(dirText) / L"*").wstring();
		HANDLE h = ::FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr,
		                              FIND_FIRST_EX_LARGE_FETCH);
		if (h != INVALID_HANDLE_VALUE)
		{
			_filesDirOk = true;
			do
			{
				const std::wstring name = fd.cFileName;
				if (name == L"." || name == L"..")
					continue;
				FileEntry e;
				e.name = name;
				e.folder = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
				e.hidden = (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) != 0;
				e.size = (static_cast<unsigned long long>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
				_fileEntries.push_back(std::move(e));
			} while (_fileEntries.size() < kMaxFolderEntries && ::FindNextFileW(h, &fd));
			::FindClose(h);
		}
		// Folders first, then names in Explorer's order.
		std::sort(_fileEntries.begin(), _fileEntries.end(), [](const FileEntry& a, const FileEntry& b) {
			if (a.folder != b.folder)
				return a.folder;
			return ::StrCmpLogicalW(a.name.c_str(), b.name.c_str()) < 0;
		});
	}

	// First row: the folder being listed.
	Item where;
	where.text = dirText;
	where.header = true;
	where.disabled = true;
	out.push_back(std::move(where));
	if (!_filesDirOk)
	{
		Item none;
		none.text = str::FilesNotFound;
		none.icon = IconKind::Folder;
		none.disabled = true;
		out.push_back(std::move(none));
		return;
	}

	const Matcher m(pq.name);
	std::vector<Item> rows;
	size_t order = 0;
	const fs::path listed(dirText);
	if (m.empty() && listed.has_parent_path() && listed.parent_path() != listed && listed.relative_path().has_filename())
	{
		Item up;
		up.text = L"..";
		up.detail = str::FilesParent;
		up.icon = IconKind::Folder;
		up.fillQuery = L"/f " + completePath(pq, L"..", true);
		up.complete = up.fillQuery;
		up.order = order++;
		rows.push_back(std::move(up));
	}
	for (const auto& e : _fileEntries)
	{
		Item it;
		it.text = e.name;
		if (!applyMatch(m, it))
			continue;
		it.dim = e.hidden;
		it.order = order++;
		if (e.folder)
		{
			it.icon = IconKind::Folder;
			it.text += L"\\";
			it.fillQuery = L"/f " + completePath(pq, e.name, true);
			it.complete = it.fillQuery;
		}
		else
		{
			it.icon = IconKind::FileType;
			it.iconFile = e.name;
			it.hint = formatSize(e.size);
			it.complete = L"/f " + completePath(pq, e.name, false);
			const std::wstring full = (fs::path(dirText) / e.name).wstring();
			it.run = [this, full] { _api.openFile(full); };
		}
		rows.push_back(std::move(it));
	}
	if (!m.empty())
		sortItems(rows);
	if (rows.empty() && m.empty())
	{
		Item none;
		none.text = str::FilesEmpty;
		none.disabled = true;
		rows.push_back(std::move(none));
	}
	for (auto& r : rows)
		out.push_back(std::move(r));
}

// ---------------------------------------------------------------------------
// /t text transforms
// ---------------------------------------------------------------------------

namespace {

std::string toUtf8FromDocument(const std::string& bytes, UINT cp)
{
	return cp == CP_UTF8 ? bytes : toUtf8(decode(bytes, cp));
}

std::string toDocumentFromUtf8(const std::string& utf8, UINT cp)
{
	return cp == CP_UTF8 ? utf8 : encode(fromUtf8(utf8), cp);
}

std::string documentRange(const NppApi& api, long long start, long long end)
{
	if (end <= start)
		return std::string();
	std::string bytes(static_cast<size_t>(end - start) + 1, '\0');
	Sci_TextRangeFull tr{};
	tr.chrg.cpMin = static_cast<Sci_Position>(start);
	tr.chrg.cpMax = static_cast<Sci_Position>(end);
	tr.lpstrText = bytes.data();
	api.sciCurrent(SCI_GETTEXTRANGEFULL, 0, reinterpret_cast<LPARAM>(&tr));
	bytes.resize(static_cast<size_t>(end - start));
	return bytes;
}

std::optional<std::string> mapCase(const std::string& utf8, bool upper)
{
	const std::wstring w = fromUtf8(utf8);
	if (w.empty())
		return std::string();
	const DWORD flags = (upper ? LCMAP_UPPERCASE : LCMAP_LOWERCASE) | LCMAP_LINGUISTIC_CASING;
	const int n = ::LCMapStringEx(LOCALE_NAME_USER_DEFAULT, flags, w.data(), static_cast<int>(w.size()), nullptr, 0,
	                              nullptr, nullptr, 0);
	if (n <= 0)
		return std::nullopt;
	std::wstring out(static_cast<size_t>(n), L'\0');
	::LCMapStringEx(LOCALE_NAME_USER_DEFAULT, flags, w.data(), static_cast<int>(w.size()), out.data(), n, nullptr,
	                nullptr, 0);
	return toUtf8(out);
}

struct TransformDef
{
	const wchar_t* key;
	const wchar_t* name;
	const wchar_t* failure; // shown when it does not apply
	std::function<std::optional<std::string>(const std::string&)> apply;
};

} // namespace

const Palette::TransformSource& Palette::transformSource()
{
	if (_transformSource)
		return *_transformSource;
	_transformSource.emplace();
	TransformSource& src = *_transformSource;
	if (_api.sciCurrent(SCI_GETSELECTIONS) > 1 || _api.sciCurrent(SCI_SELECTIONISRECTANGLE))
	{
		src.reason = str::TransformMulti;
		return src;
	}
	if (_api.sciCurrent(SCI_GETREADONLY))
	{
		src.reason = str::TransformReadOnly;
		return src;
	}
	src.start = static_cast<long long>(_api.sciCurrent(SCI_GETSELECTIONSTART));
	src.end = static_cast<long long>(_api.sciCurrent(SCI_GETSELECTIONEND));
	src.selection = src.end > src.start;
	if (!src.selection)
	{
		src.start = 0;
		src.end = static_cast<long long>(_api.sciCurrent(SCI_GETLENGTH));
	}
	src.usable = true;
	if (src.end - src.start <= kMaxEagerTransform)
	{
		src.utf8 = toUtf8FromDocument(documentRange(_api, src.start, src.end), documentCodePage(_api));
		src.loaded = true;
	}
	return src;
}

void Palette::transforms(const Query& q, std::vector<Item>& out)
{
	const TransformSource& src = transformSource();
	if (!src.usable)
	{
		Item info;
		info.text = src.reason ? src.reason : L"";
		info.icon = IconKind::Transform;
		info.disabled = true;
		out.push_back(std::move(info));
		return;
	}

	// Indentation and line ends as the editor uses them.
	const bool tabs = _api.sciCurrent(SCI_GETUSETABS) != 0;
	auto indentWidth = static_cast<int>(_api.sciCurrent(SCI_GETINDENT));
	if (indentWidth <= 0)
		indentWidth = static_cast<int>(_api.sciCurrent(SCI_GETTABWIDTH));
	const std::string indent = tabs ? std::string("\t") : std::string(static_cast<size_t>(std::clamp(indentWidth, 1, 8)), ' ');
	const auto eolMode = _api.sciCurrent(SCI_GETEOLMODE);
	const std::string eol = eolMode == SC_EOL_CRLF ? "\r\n" : eolMode == SC_EOL_CR ? "\r" : "\n";

	auto textResult = [](std::string r) -> std::optional<std::string> {
		if (!transform::isValidUtf8(r))
			return std::nullopt;
		return r;
	};
	const std::vector<TransformDef> defs = {
		{ L"upper", str::TransformUpper, nullptr, [](const std::string& t) { return mapCase(t, true); } },
		{ L"lower", str::TransformLower, nullptr, [](const std::string& t) { return mapCase(t, false); } },
		{ L"b64enc", str::TransformBase64Encode, nullptr,
		  [](const std::string& t) { return std::optional<std::string>(transform::base64Encode(t)); } },
		{ L"b64dec", str::TransformBase64Decode, str::TransformNotBase64,
		  [](const std::string& t) -> std::optional<std::string> {
			  auto r = transform::base64Decode(t);
			  if (!r || !transform::isValidUtf8(*r))
				  return std::nullopt;
			  return r;
		  } },
		{ L"urlenc", str::TransformUrlEncode, nullptr,
		  [](const std::string& t) { return std::optional<std::string>(transform::urlEncode(t)); } },
		{ L"urldec", str::TransformUrlDecode, str::TransformNotText,
		  [textResult](const std::string& t) { return textResult(transform::urlDecode(t)); } },
		{ L"jsonpretty", str::TransformJsonPretty, str::TransformNotJson,
		  [indent, eol](const std::string& t) { return transform::formatJson(t, true, indent, eol); } },
		{ L"jsoncompact", str::TransformJsonCompact, str::TransformNotJson,
		  [](const std::string& t) { return transform::formatJson(t, false, "", ""); } },
		{ L"sort", str::TransformSort, nullptr,
		  [eol](const std::string& t) { return std::optional<std::string>(transform::sortLines(t, eol, false)); } },
		{ L"sortdesc", str::TransformSortDesc, nullptr,
		  [eol](const std::string& t) { return std::optional<std::string>(transform::sortLines(t, eol, true)); } },
		{ L"dedupe", str::TransformDedupe, nullptr,
		  [eol](const std::string& t) { return std::optional<std::string>(transform::removeDuplicateLines(t, eol)); } },
	};

	const Matcher m(q.text);
	const UINT cp = documentCodePage(_api);
	const HWND npp = _api.npp();
	size_t order = 0;
	for (const auto& d : defs)
	{
		Item it;
		it.text = d.name;
		it.detail = src.selection ? str::TransformOnSelection : str::TransformOnDocument;
		it.icon = IconKind::Transform;
		it.usageKey = std::wstring(L"transform:") + d.key;
		if (!applyMatch(m, it))
			continue;
		const int bonus = _usage.bonus(it.usageKey);
		it.score = m.empty() ? bonus : it.score + usageNudge(m, bonus);
		it.order = order++;

		// Small enough: work it out now, so a transform that does not apply
		// is shown as such instead of failing after Enter.
		std::shared_ptr<std::string> ready;
		if (src.loaded)
		{
			std::optional<std::string> r = d.apply(src.utf8);
			if (!r)
			{
				it.hint = d.failure ? d.failure : L"";
				it.disabled = true;
				it.dim = true;
			}
			else
			{
				if (*r == src.utf8)
					it.hint = str::TransformNoChange;
				ready = std::make_shared<std::string>(std::move(*r));
			}
		}
		const long long start = src.start;
		const long long end = src.end;
		const bool selection = src.selection;
		const auto apply = d.apply;
		const std::wstring name = d.name;
		const wchar_t* failure = d.failure;
		it.run = [this, npp, ready, start, end, selection, apply, name, failure, cp] {
			std::string result;
			if (ready)
				result = *ready;
			else
			{
				const std::string source = toUtf8FromDocument(documentRange(_api, start, end), cp);
				std::optional<std::string> r = apply(source);
				if (!r)
				{
					wchar_t msg[512];
					::swprintf_s(msg, str::TransformFailedFmt, name.c_str(), failure ? failure : L"");
					::MessageBoxW(npp, msg, str::TransformFailedTitle, MB_OK | MB_ICONWARNING);
					return;
				}
				result = std::move(*r);
			}
			const std::string bytes = toDocumentFromUtf8(result, cp);
			_api.sciCurrent(SCI_BEGINUNDOACTION);
			_api.sciCurrent(SCI_SETTARGETRANGE, static_cast<WPARAM>(start), static_cast<LPARAM>(end));
			_api.sciCurrent(SCI_REPLACETARGET, bytes.size(), reinterpret_cast<LPARAM>(bytes.data()));
			_api.sciCurrent(SCI_ENDUNDOACTION);
			if (selection)
				_api.sciCurrent(SCI_SETSEL, static_cast<WPARAM>(start), static_cast<LPARAM>(start + static_cast<long long>(bytes.size())));
			_api.focusEditor();
		};
		out.push_back(std::move(it));
	}
	if (!m.empty())
		sortItems(out);
}

// ---------------------------------------------------------------------------
// /? prefixes
// ---------------------------------------------------------------------------

void Palette::help(const Query&, std::vector<Item>& out)
{
	Item actions;
	actions.text = str::HelpActionsHint;
	actions.icon = IconKind::Action;
	actions.fillQuery = L" ";
	out.push_back(std::move(actions));

	for (const auto& p : prefixes())
	{
		Item it;
		std::wstring shown = p.prefix;
		while (!shown.empty() && shown.back() == L' ')
			shown.pop_back();
		it.hint = shown;
		it.fillQuery = p.mode == Mode::Help ? std::wstring() : std::wstring(p.prefix);
		switch (p.mode)
		{
			case Mode::Documents: it.text = str::HelpDocuments; it.icon = IconKind::Documents; break;
			case Mode::GoTo: it.text = str::HelpGoTo; it.icon = IconKind::GoTo; break;
			case Mode::Files: it.text = str::HelpFiles; it.icon = IconKind::Folder; break;
			case Mode::Transform: it.text = str::HelpTransform; it.icon = IconKind::Transform; break;
			case Mode::Language: it.text = str::HelpLanguage; it.icon = IconKind::Language; break;
			case Mode::Session: it.text = str::HelpSession; it.icon = IconKind::Session; break;
			case Mode::Bookmark: it.text = str::HelpBookmark; it.icon = IconKind::Bookmark; break;
			case Mode::Grep: it.text = str::HelpGrep; it.icon = IconKind::Search; break;
			case Mode::Recent: it.text = str::HelpRecent; it.icon = IconKind::Recent; break;
			case Mode::Help: it.text = str::HelpHelp; it.icon = IconKind::Help; it.disabled = true; break;
			case Mode::Actions: break;
		}
		out.push_back(std::move(it));
	}
}

} // namespace dp::palette
