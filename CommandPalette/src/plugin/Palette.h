// Command Palette plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The plugin's controller: Notepad++ glue, settings, and the item providers
// for each mode of the palette (Providers.cpp).

#pragma once

#include "core/Query.h"
#include "core/UsageHistory.h"

#include "IconCache.h"
#include "Scintilla.h"
#include "NppApi.h"
#include "PluginInterface.h"

#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace dp::palette {

class PaletteDlg;

enum class IconKind
{
	None,
	Action,
	Documents,
	Folder,
	Transform,
	GoTo,
	Language,
	Session,
	Bookmark,
	Search,
	Recent,
	Help,
	FileType, // Windows icon for Item::iconFile
	Untitled,
};

struct Item
{
	std::wstring text;   // main text
	std::wstring detail; // dimmed after the text: menu path, folder, ...
	std::wstring hint;   // right-aligned: shortcut, line number, ...
	IconKind icon = IconKind::None;
	std::wstring iconFile;
	bool document = false; // an open document: the row has a column for the asterisk of `modified`
	bool modified = false; // ... with unsaved changes
	bool readOnly = false; // ... read-only: a lock in the corner of the icon
	bool checked = false;  // a checked menu command / the current language
	bool dim = false;      // e.g. a document deleted on disk
	bool disabled = false; // information row: Enter does nothing
	bool header = false;   // a caption row ("Recently used"), drawn without an icon
	int score = 0;
	size_t order = 0;      // original order, for stable sorting
	std::wstring usageKey; // recorded when run, ranks it higher next time
	std::wstring fillQuery; // Enter puts this into the search box instead of running
	std::wstring complete;  // Tab puts this into the search box (/f path completion)
	std::vector<int> textHits;   // matched characters, drawn highlighted
	std::vector<int> detailHits;
	std::function<void()> run;
	std::function<void()> preview; // shows the target in the editor while the row is selected (/g, /b)
};

// A command of Notepad++'s menu bar (also plugin commands).
struct MenuEntry
{
	std::wstring name;
	std::wstring shortcut;
	std::wstring path; // "Edit › Line Operations"
	UINT id = 0;
	bool checked = false;
};

// An open document, from Document Pane (same order and state) or, without
// it, from Notepad++'s tabs.
struct DocRow
{
	std::uintptr_t id = 0;
	std::wstring displayName;
	std::wstring fileName;
	std::wstring folder;
	bool modified = false;
	bool readOnly = false;
	bool untitled = false;
	bool unavailable = false;
	bool active = false;
};

// A session file and how many files it holds.
struct SessionRow
{
	std::wstring path;
	int files = 0;
};

enum CommandIndex
{
	kCmdPalette = 0,
	kCmdDocuments,
	kCmdGoToLine,
	kCmdSearch,
	kCmdFiles,
	kCmdTransform,
	kCmdSeparator,
	kCmdAbout,
	kCmdCount
};

class Palette
{
public:
	static Palette& instance();

	Palette();
	~Palette();
	Palette(const Palette&) = delete;
	Palette& operator=(const Palette&) = delete;

	// Notepad++ plugin interface
	void setModule(HINSTANCE hInst) { _hInst = hInst; _icons.init(hInst); }
	void setInfo(const NppData& data);
	FuncItem* funcItems(int* count);
	void notify(SCNotification* n);

	// Commands
	void show(const std::wstring& initialText);
	void showAbout();

	// Used by the popup
	std::vector<Item> query(const std::wstring& text);
	void execute(const Item& item); // called after the popup has closed
	HICON iconFor(const Item& item, int size);
	// Drawn on top of the icon of a read-only document.
	HICON readOnlyBadge(int size);
	// Live preview: the popup calls preview() when the selected row changes
	// and endPreview() when it closes (restore = put the editor back).
	void preview(const Item& item);
	void endPreview(bool restore);
	// /g searches large documents in steps: while grepPending(), the popup
	// calls grepStep() on a timer and queries again to show the progress.
	bool grepPending() const noexcept;
	void grepStep();
	// Documents above this size use a longer typing pause before /g searches.
	long long currentDocumentLength() const { return static_cast<long long>(_api.sciCurrent(SCI_GETLENGTH)); }
	NppApi& api() noexcept { return _api; }
	HINSTANCE hInst() const noexcept { return _hInst; }

private:
	// Providers (Providers.cpp)
	void actions(const Query& q, std::vector<Item>& out);
	void documents(const Query& q, std::vector<Item>& out);
	void goTo(const Query& q, std::vector<Item>& out);
	void languages(const Query& q, std::vector<Item>& out);
	void sessions(const Query& q, std::vector<Item>& out);
	void bookmarks(const Query& q, std::vector<Item>& out);
	void grep(const Query& q, std::vector<Item>& out);
	void recentFiles(const Query& q, std::vector<Item>& out);
	void files(const Query& q, std::vector<Item>& out);
	void transforms(const Query& q, std::vector<Item>& out);
	void help(const Query& q, std::vector<Item>& out);

	const std::vector<MenuEntry>& menuSnapshot();
	const std::vector<DocRow>& documentSnapshot();
	const std::vector<SessionRow>& sessionSnapshot();
	void activateDocument(std::uintptr_t id);
	void goToPosition(long long line, long long column); // 1-based; column 0 = start of line
	void previewRange(long long line0, long long selStart, long long selEnd);
	std::wstring filesBaseFolder() const;
	void rememberSession(const std::wstring& path);
	void loadSettings();
	void saveSettings();
	std::filesystem::path settingsFile() const;

	HINSTANCE _hInst = nullptr;
	NppApi _api;
	IconCache _icons;
	FuncItem _funcItems[kCmdCount]{};
	std::unique_ptr<PaletteDlg> _dlg;
	bool _ready = false;
	bool _settingsLoaded = false;

	UsageHistory _usage;
	std::vector<std::wstring> _sessions; // most recently used first

	// Taken when the popup opens: the menu does not change while it is open.
	std::optional<std::vector<MenuEntry>> _menu;
	std::optional<std::vector<DocRow>> _docs;
	std::optional<std::vector<SessionRow>> _sessionRows;
	bool _fromDocumentPane = false; // _docs came from Document Pane

	// /f: the last folder listed, so typing does not list it again.
	struct FileEntry
	{
		std::wstring name;
		bool folder = false;
		bool hidden = false;
		unsigned long long size = 0;
	};
	std::wstring _filesDir;
	bool _filesDirOk = false;
	std::vector<FileEntry> _fileEntries;

	// /t: the text the transforms work on, read once per opening.
	struct TransformSource
	{
		long long start = 0;
		long long end = 0;
		bool selection = false; // false: the whole document
		bool usable = false;    // one plain selection, document not read-only
		const wchar_t* reason = nullptr; // why not usable
		std::string utf8;
		bool loaded = false;    // utf8 holds the text (small enough to work on at once)
	};
	std::optional<TransformSource> _transformSource;
	const TransformSource& transformSource();

	// Editor state saved by the first preview, put back by endPreview(true).
	struct PreviewState
	{
		bool active = false;
		HWND sci = nullptr;
		DocId buffer = 0;
		long long anchor = 0;
		long long caret = 0;
		long long firstLine = 0;
		long long xOffset = 0;
		bool multi = false; // several or rectangular selections: only scroll
	};
	PreviewState _preview;

	// /g: the running search.
	struct GrepState
	{
		std::wstring query;
		std::string needle; // in the document's encoding
		HWND sci = nullptr;
		DocId buffer = 0;
		UINT cp = 0;
		long long length = 0;
		long long next = 0; // where the next step starts
		bool done = false;
		bool truncated = false; // kMaxGrepLines reached
		std::vector<Item> found;
	};
	std::optional<GrepState> _grep;
};

} // namespace dp::palette
