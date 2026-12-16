// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Controller: owns the model, the list view-model, the shading histories and
// the settings; turns Notepad++ notifications into model updates and panel
// actions into Notepad++ commands. The panel (DocumentPaneDlg) only reads from
// here and calls the action methods.

#pragma once

#include "core/DocumentList.h"
#include "core/DocumentModel.h"
#include "core/Settings.h"
#include "core/ShadingHistory.h"

#include "IconCache.h"
#include "NppApi.h"
#include "ShellUtil.h"

#include <windows.h>

#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace dp {

class DocumentPaneDlg;

// Indexes into the plugin's FuncItem array (Plugins > Document Pane).
enum CommandIndex : int
{
	kCmdShowPane = 0,
	kCmdPrevious,
	kCmdNext,
	kCmdShowActive,
	kCmdFilter,
	kCmdCloseUntitled,
	kCmdSeparator,
	kCmdSettings,
	kCmdAbout,
	kCmdCount
};

// What the panel has to redraw.
enum RefreshFlags : unsigned
{
	kRefreshRepaint = 1u << 0,   // icons, colours, tooltips
	kRefreshRows = 1u << 1,      // order/filter/membership changed
	kRefreshSelection = 1u << 2, // select the active document and scroll to it
	kRefreshTheme = 1u << 3,     // dark mode / editor colours / DPI changed
	kRefreshLayout = 1u << 4,    // toolbar shown/hidden
};

class Controller
{
public:
	Controller();
	~Controller();
	Controller(const Controller&) = delete;
	Controller& operator=(const Controller&) = delete;

	static Controller& instance();

	// ---- plugin interface ----------------------------------------------------
	void setModule(HINSTANCE hInst);
	void setInfo(const NppData& data);
	FuncItem* funcItems(int* count);
	void notify(SCNotification* n);
	void cleanup();

	// ---- menu commands --------------------------------------------------------
	void togglePanel();
	void showPanel(bool show);
	void previousDocument();
	void nextDocument();
	void showActiveDocument();
	void filterDocuments(); // shows the panel and focuses its filter field
	// NPPM_MSGTOPLUGIN from another plugin (see DocumentPaneInterop.h).
	void onInteropMessage(long msg, void* info);
	void closeUntitledDocuments();
	void openSettings();
	void openAbout();

	// ---- read access for the panel ---------------------------------------------
	HINSTANCE hInst() const noexcept { return _hInst; }
	const NppApi& api() const noexcept { return _api; }
	const DocumentModel& model() const noexcept { return _model; }
	DocumentList& list() noexcept { return _list; }
	const ShadingHistory& history() const noexcept { return _history; }
	const Settings& settings() const noexcept { return _settings; }
	IconCache& icons() noexcept { return _icons; }
	DocId activeDocument() const noexcept { return _active; }
	bool isReady() const noexcept { return _ready; }
	// True while the controller activates documents temporarily (closing, probing).
	bool isBusy() const noexcept { return _busy > 0; }

	// ---- actions from the panel -----------------------------------------------
	void activateDocument(DocId id);
	bool closeDocument(DocId id);
	void closeOtherDocuments(DocId keep);
	// Closes several documents with one combined Save/Discard/Cancel question
	// for the ones with unsaved changes (instead of one question each).
	void closeDocuments(const std::vector<DocId>& ids);
	void setFilterText(const std::wstring& text);
	void setSortOrder(SortOrder order);
	void setUntitledFirst(bool on);
	void clearHistory();
	// Rows can be dragged to a new place: Custom Sorting (the plugin's own order)
	// and Tab Order (the tab is moved on Notepad++'s tab bar).
	bool canReorderRows() const noexcept;
	// Where a dragged row may be dropped: the first and the last insertion
	// index (display rows). In Tab Order a tab stays on its own tab bar.
	std::pair<int, int> dropRange(DocId moved) const;
	void moveDocumentBefore(DocId moved, DocId before);
	// On a multiple selection.
	void saveDocuments(const std::vector<DocId>& ids);
	void copyLocations(const std::vector<DocId>& ids);
	void moveToOtherView(const std::vector<DocId>& ids);
	void openFiles(const std::vector<std::wstring>& files);
	void toolbarCommand(int nppMenuCmd);

	// Context menu commands on a specific document.
	void openDialogFrom(DocId id);
	void copyLocation(DocId id);
	void renameDocument(DocId id);
	void deleteDocument(DocId id);
	void reloadDocument(DocId id);
	void openContainingFolderOf(DocId id);
	void printDocument(DocId id);

	void applySettings(const Settings& s);
	void onPanelHiddenByUser();

	// Background colour of a row (nullopt = normal), for the current list background.
	std::optional<COLORREF> rowShade(DocId id, COLORREF listBack) const;
	// Colour of a row's bar (nullopt = not recently edited).
	std::optional<COLORREF> rowEditBar(DocId id, COLORREF listBack) const;

	// Message-only window procedure (timers, deferred work).
	LRESULT onMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

private:
	class BusyScope;
	friend class BusyScope;

	// Model maintenance
	void buildInitialList();
	void reconcile();
	bool addDocument(DocId id, const std::unordered_map<DocId, TabIconStatus>* tabStatus = nullptr, bool probeTab = true);
	void removeDocument(DocId id);
	void refreshPath(DocId id);
	void resetDiskBaseline(DocId id);
	void checkDisk(DocId id);
	void pollDisk();
	void queueStatusCheck(DocId id);
	void processStatusChecks();
	void scheduleReconcile();
	void setActive(DocId id);
	void endBusy();
	DocId bufferOfScintilla(HWND hwnd) const;

	// Closing helpers
	bool closeEverywhere(DocId id);
	void restoreActive(DocId prev, int prevView);
	void moveTabBefore(DocId moved, DocId before);
	void runOnDocument(DocId id, int nppMenuCmd, bool returnToPrevious);

	// Panel
	void ensurePanel();
	void refreshPane(unsigned flags);
	// After a change of a document's state or file times: repaints, and with
	// Last Edit also updates the rows, because their order can depend on it.
	void refreshState();
	void noteUserEdit(DocId id);
	void updateMenuCheck();

	// Settings / state
	std::filesystem::path settingsFile() const;
	void saveSettings();
	void captureState(bool withVisibility);
	void restoreHistories();

	HINSTANCE _hInst = nullptr;
	NppApi _api;
	std::unique_ptr<Collator> _collator;
	DocumentModel _model;
	DocumentList _list;
	ShadingHistory _history;
	Settings _settings;
	IconCache _icons;
	std::unique_ptr<DocumentPaneDlg> _pane;
	FuncItem _funcItems[kCmdCount]{};

	HWND _msgWnd = nullptr;
	bool _ready = false;
	bool _shuttingDown = false;
	int _busy = 0;
	bool _ownEdit = false; // a text change made by the plugin itself: not an edit by the user
	DocId _active = kNoDoc;
	bool _reconcilePending = false;
	unsigned _visibleViews = 0; // NppApi::visibleViews() at the last check
	std::unordered_set<DocId> _statusQueue;
	bool _statusPosted = false;
	std::unordered_set<DocId> _snapshotDirty;

	struct Baseline
	{
		bool known = false;
		std::uint64_t lastWrite = 0;
	};
	std::unordered_map<DocId, Baseline> _disk;
	size_t _pollCursor = 0;

	HICON _toolbarIcon = nullptr;
	HICON _toolbarIconDark = nullptr;
	HBITMAP _toolbarBmp = nullptr;
};

} // namespace dp
