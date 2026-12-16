// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "Controller.h"

#include <unordered_set>

#include "AboutDlg.h"
#include "CloseUntitledDlg.h"
#include "DocumentPaneDlg.h"
#include "DocumentPaneInterop.h"
#include "SettingsDlg.h"
#include "Strings.h"
#include "resource.h"

#include "menuCmdID.h"

#include <commctrl.h>

#include <algorithm>

namespace dp {

namespace {

constexpr UINT_PTR kTimerReconcile = 1;
constexpr UINT_PTR kTimerPollDisk = 2;
constexpr UINT kPollIntervalMs = 1500;
constexpr size_t kPollBudget = 40; // files checked per poll tick
constexpr UINT WM_DP_STATUSCHECK = WM_APP + 1;
constexpr wchar_t kMsgWndClass[] = L"DocumentPane_MessageWindow";

// Menu command callbacks (FuncItem::_pFunc).
void cmdShowPane() { Controller::instance().togglePanel(); }
void cmdPrevious() { Controller::instance().previousDocument(); }
void cmdNext() { Controller::instance().nextDocument(); }
void cmdShowActive() { Controller::instance().showActiveDocument(); }
void cmdFilter() { Controller::instance().filterDocuments(); }
void cmdCloseUntitled() { Controller::instance().closeUntitledDocuments(); }
void cmdSettings() { Controller::instance().openSettings(); }
void cmdAbout() { Controller::instance().openAbout(); }

LRESULT CALLBACK msgWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	return Controller::instance().onMessage(hwnd, msg, wParam, lParam);
}

void setItem(FuncItem& item, const wchar_t* name, PFUNCPLUGINCMD fn)
{
	wcsncpy_s(item._itemName, name, _TRUNCATE);
	item._pFunc = fn;
	item._init2Check = false;
	item._pShKey = nullptr; // no default shortcuts: assign them in the Shortcut Mapper
}

} // namespace

// While busy, temporary activations do not count as "viewed" and the panel
// does not follow them. At the end the real active document is synced once.
class Controller::BusyScope
{
public:
	explicit BusyScope(Controller& c) : _c(c) { ++_c._busy; }
	~BusyScope()
	{
		if (--_c._busy == 0)
			_c.endBusy();
	}
	BusyScope(const BusyScope&) = delete;
	BusyScope& operator=(const BusyScope&) = delete;

private:
	Controller& _c;
};

Controller& Controller::instance()
{
	static Controller c;
	return c;
}

Controller::Controller()
    : _collator(makeDefaultCollator()), _model(*_collator), _list(_model), _icons(nullptr)
{
	setItem(_funcItems[kCmdShowPane], str::MenuShowPane, cmdShowPane);
	setItem(_funcItems[kCmdPrevious], str::MenuPrevious, cmdPrevious);
	setItem(_funcItems[kCmdNext], str::MenuNext, cmdNext);
	setItem(_funcItems[kCmdShowActive], str::MenuShowActive, cmdShowActive);
	setItem(_funcItems[kCmdFilter], str::MenuFilter, cmdFilter);
	setItem(_funcItems[kCmdCloseUntitled], str::MenuCloseUntitled, cmdCloseUntitled);
	setItem(_funcItems[kCmdSeparator], L"", nullptr);
	setItem(_funcItems[kCmdSettings], str::MenuSettings, cmdSettings);
	setItem(_funcItems[kCmdAbout], str::MenuAbout, cmdAbout);
}

Controller::~Controller() = default;

void Controller::setModule(HINSTANCE hInst)
{
	_hInst = hInst;
	_icons.init(hInst);
}

void Controller::setInfo(const NppData& data)
{
	_api.init(data);
	_settings.load(settingsFile());
	_list.setSortOptions(_settings.sort);

	WNDCLASSEXW wc{};
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = msgWndProc;
	wc.hInstance = _hInst;
	wc.lpszClassName = kMsgWndClass;
	::RegisterClassExW(&wc);
	_msgWnd = ::CreateWindowExW(0, kMsgWndClass, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, _hInst, nullptr);
}

FuncItem* Controller::funcItems(int* count)
{
	*count = kCmdCount;
	return _funcItems;
}

void Controller::cleanup()
{
	if (_msgWnd)
	{
		::KillTimer(_msgWnd, kTimerReconcile);
		::KillTimer(_msgWnd, kTimerPollDisk);
		::DestroyWindow(_msgWnd);
		_msgWnd = nullptr;
	}
	// The panel window, the toolbar icons and the row icons stay alive until
	// Notepad++ has destroyed its windows: they are released with the process.
}

std::filesystem::path Controller::settingsFile() const
{
	const std::wstring dir = _api.pluginsConfigDir();
	if (dir.empty())
		return std::filesystem::path(L"DocumentPane.ini");
	return std::filesystem::path(dir) / L"DocumentPane.ini";
}

// ---------------------------------------------------------------------------
// Notifications
// ---------------------------------------------------------------------------

DocId Controller::bufferOfScintilla(HWND hwnd) const
{
	const int view = _api.viewOfScintilla(hwnd);
	if (view < 0)
		return kNoDoc; // e.g. Notepad++'s invisible editor used for Save All
	return _api.visibleBuffer(view);
}

void Controller::notify(SCNotification* n)
{
	const UINT code = n->nmhdr.code;
	const auto hwndFrom = reinterpret_cast<HWND>(n->nmhdr.hwndFrom);

	// Scintilla notifications come from the two editor views.
	if (hwndFrom == _api.scintilla(0) || hwndFrom == _api.scintilla(1))
	{
		if (!_ready || _shuttingDown)
			return;
		switch (code)
		{
			case SCN_MODIFIED:
				if (n->modificationType & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT))
				{
					const DocId id = bufferOfScintilla(hwndFrom);
					if (!_ownEdit && _model.contains(id))
						noteUserEdit(id);
				}
				break;
			case SCN_SAVEPOINTLEFT:
			case SCN_SAVEPOINTREACHED:
			{
				const DocId id = bufferOfScintilla(hwndFrom);
				const Document* d = _model.find(id);
				if (!d)
					break;
				const bool reached = code == SCN_SAVEPOINTREACHED;
				if (reached && d->changedOnDisk)
					resetDiskBaseline(id); // reloaded from disk
				if (_model.setModified(id, !reached))
					refreshState();
				// Notepad++ may keep the document dirty (unsynced, loaded from a
				// snapshot). It updates its tab icon after plugins are notified,
				// so read the final state a moment later.
				queueStatusCheck(id);
				break;
			}
			default:
				break;
		}
		return;
	}

	switch (code)
	{
		case NPPN_TBMODIFICATION:
		{
			_toolbarBmp = static_cast<HBITMAP>(::LoadImageW(_hInst, MAKEINTRESOURCEW(IDB_PANE_TOOLBAR), IMAGE_BITMAP, 0, 0,
			                                                LR_LOADMAP3DCOLORS | LR_LOADTRANSPARENT));
			_toolbarIcon = static_cast<HICON>(::LoadImageW(_hInst, MAKEINTRESOURCEW(IDI_PANE_L), IMAGE_ICON, 0, 0,
			                                               LR_LOADTRANSPARENT | LR_DEFAULTSIZE));
			_toolbarIconDark = static_cast<HICON>(::LoadImageW(_hInst, MAKEINTRESOURCEW(IDI_PANE_D), IMAGE_ICON, 0, 0,
			                                                   LR_LOADTRANSPARENT | LR_DEFAULTSIZE));
			_api.addToolbarIcon(_funcItems[kCmdShowPane]._cmdID, _toolbarBmp, _toolbarIcon, _toolbarIconDark);
			break;
		}

		case NPPN_READY:
			_ready = true;
			buildInitialList();
			if (_settings.panelVisible && !(_pane && _pane->isPanelVisible()))
				showPanel(true);
			updateMenuCheck();
			::SetTimer(_msgWnd, kTimerPollDisk, kPollIntervalMs, nullptr);
			break;

		case NPPN_BEFORESHUTDOWN:
			captureState(true);
			saveSettings();
			_shuttingDown = true;
			break;

		case NPPN_CANCELSHUTDOWN:
			_shuttingDown = false;
			scheduleReconcile();
			break;

		case NPPN_SHUTDOWN:
			if (!_shuttingDown)
				captureState(true);
			_shuttingDown = true;
			saveSettings();
			cleanup();
			break;

		case NPPN_FILEOPENED:
			if (_ready && !_shuttingDown)
				scheduleReconcile(); // coalesced: many files open at once during a session load
			break;

		case NPPN_SNAPSHOTDIRTYFILELOADED:
			if (_ready && !_shuttingDown)
			{
				_snapshotDirty.insert(static_cast<DocId>(n->nmhdr.idFrom));
				scheduleReconcile();
			}
			break;

		case NPPN_FILELOADFAILED:
			if (_model.setLoadFailed(static_cast<DocId>(n->nmhdr.idFrom), true))
				refreshPane(kRefreshRepaint);
			break;

		case NPPN_FILECLOSED:
			if (_ready && !_shuttingDown)
			{
				removeDocument(static_cast<DocId>(n->nmhdr.idFrom));
				refreshPane(kRefreshRows);
			}
			break;

		case NPPN_FILERENAMED:
			if (_ready && !_shuttingDown)
			{
				const auto id = static_cast<DocId>(n->nmhdr.idFrom);
				refreshPath(id);
				resetDiskBaseline(id);
				refreshPane(kRefreshRows | kRefreshSelection);
			}
			break;

		case NPPN_FILESAVED:
			if (_ready && !_shuttingDown)
			{
				const auto id = static_cast<DocId>(n->nmhdr.idFrom);
				if (!_model.contains(id))
					addDocument(id);
				refreshPath(id); // save-as changes name and path
				_model.setModified(id, false);
				_model.setLoadFailed(id, false);
				resetDiskBaseline(id);
				queueStatusCheck(id);
				refreshPane(kRefreshRows | kRefreshSelection);
			}
			break;

		case NPPN_FILEDELETED:
			if (_ready && !_shuttingDown)
			{
				// Sent when Notepad++ deletes the file (the document then closes)
				// and when it finds that the file was deleted by another program.
				const auto id = static_cast<DocId>(n->nmhdr.idFrom);
				if (_model.contains(id))
				{
					_model.setDeletedOnDisk(id, true);
					_model.setChangedOnDisk(id, false);
					refreshPane(kRefreshRepaint);
				}
				scheduleReconcile();
			}
			break;

		case NPPN_BUFFERACTIVATED:
			if (_ready && !_shuttingDown)
			{
				const auto id = static_cast<DocId>(n->nmhdr.idFrom);
				if (!_model.contains(id))
				{
					// New documents (File > New, the "new 1" that replaces the last
					// closed tab) are not announced with NPPN_FILEOPENED.
					// The dirty state is read just after (queueStatusCheck below).
					if (addDocument(id, nullptr, false))
						refreshPane(kRefreshRows);
					// It may also be the placeholder Notepad++ puts into a view
					// that it hides right after (last document closed or moved
					// to the other view): the reconcile pass drops it then.
					scheduleReconcile();
				}
				else if (_settings.sort.order == SortOrder::TabOrder)
				{
					// A tab dragged to the other view is not announced with
					// NPPN_DOCORDERCHANGED; it is activated there.
					scheduleReconcile();
				}
				const unsigned views = _api.visibleViews();
				if (views != _visibleViews)
				{
					_visibleViews = views;
					scheduleReconcile();
				}
				setActive(id);
				if (!_busy)
				{
					const Document* d = _model.find(id);
					const bool modified = _api.sciCurrent(SCI_GETMODIFY) != 0;
					if (d && !d->modified && modified && _model.setModified(id, true))
						refreshState();
					queueStatusCheck(id);
					checkDisk(id);
				}
			}
			break;

		case NPPN_DOCORDERCHANGED:
			if (_ready && !_shuttingDown)
				scheduleReconcile();
			break;

		case NPPN_READONLYCHANGED:
			if (_ready && !_shuttingDown)
			{
				const auto id = reinterpret_cast<DocId>(n->nmhdr.hwndFrom);
				const auto status = static_cast<unsigned>(n->nmhdr.idFrom);
				bool changed = _model.setReadOnly(id, (status & DOCSTATUS_READONLY) != 0);
				changed |= _model.setModified(id, (status & DOCSTATUS_BUFFERDIRTY) != 0);
				if (changed)
					refreshState();
			}
			break;

		case NPPN_GLOBALMODIFIED:
			if (_ready && !_shuttingDown)
			{
				// Replace All: Notepad++ (8.6.5+) no longer sends SCN_MODIFIED for it.
				const auto id = reinterpret_cast<DocId>(n->nmhdr.hwndFrom);
				if (_model.contains(id))
				{
					if (_model.setModified(id, true))
						refreshState();
					noteUserEdit(id);
					queueStatusCheck(id);
				}
			}
			break;

		case NPPN_DARKMODECHANGED:
		case NPPN_WORDSTYLESUPDATED:
			refreshPane(kRefreshTheme);
			break;

		default:
			break;
	}
}

// ---------------------------------------------------------------------------
// Model maintenance
// ---------------------------------------------------------------------------

void Controller::buildInitialList()
{
	_model.clear();
	_history.clear();
	_disk.clear();

	// Main view first, then the sub view, in tab order: documents restored from
	// the session keep the session's order as their opening order.
	const auto statuses = [this] {
		std::unordered_map<DocId, TabIconStatus> m;
		for (DocId id : _api.allBuffers())
			m[id] = TabIconStatus::Unknown;
		HWND tab = nullptr;
		while ((tab = ::FindWindowExW(_api.npp(), tab, WC_TABCONTROLW, nullptr)) != nullptr)
		{
			const int n = TabCtrl_GetItemCount(tab);
			for (int i = 0; i < n; ++i)
			{
				TCITEMW item{};
				item.mask = TCIF_PARAM | TCIF_IMAGE;
				if (!TabCtrl_GetItem(tab, i, &item))
					continue;
				auto it = m.find(static_cast<DocId>(item.lParam));
				if (it != m.end())
					it->second = item.iImage == 0 ? TabIconStatus::Saved
					           : item.iImage == 1 ? TabIconStatus::Unsaved
					           : item.iImage == 2 ? TabIconStatus::ReadOnly
					                              : TabIconStatus::Unknown;
			}
		}
		return m;
	}();
	for (DocId id : _api.allBuffers())
		addDocument(id, &statuses);

	_visibleViews = _api.visibleViews();
	_model.setTabOrder(_api.allBuffers());
	_model.applyCustomOrderKeys(_settings.customOrder);
	restoreHistories();
	_active = _api.currentBuffer();
	_history.touchView(_active);
	refreshPane(kRefreshRows | kRefreshSelection | kRefreshRepaint);
}

bool Controller::addDocument(DocId id, const std::unordered_map<DocId, TabIconStatus>* tabStatus, bool probeTab)
{
	if (id == kNoDoc || _model.contains(id))
		return false;
	bool ok = false;
	const std::wstring path = _api.fullPath(id, &ok);
	if (!ok)
		return false;
	_model.add(id, path);

	TabIconStatus st = TabIconStatus::Unknown;
	if (tabStatus)
	{
		auto it = tabStatus->find(id);
		if (it != tabStatus->end())
			st = it->second;
	}
	else if (probeTab)
	{
		st = _api.tabIconStatus(id);
	}
	if (st == TabIconStatus::Unsaved || _snapshotDirty.count(id))
		_model.setModified(id, true);
	_snapshotDirty.erase(id);

	const Document* d = _model.find(id);
	if (d && !d->untitled)
	{
		const DiskState disk = queryDiskState(d->path);
		if (st == TabIconStatus::ReadOnly || disk.readOnly)
			_model.setReadOnly(id, true);
		if (disk.exists)
			_model.setFileTimes(id, disk.created, disk.lastWrite);
		if (!isNetworkPath(d->path))
			resetDiskBaseline(id);
	}
	else if (st == TabIconStatus::ReadOnly)
	{
		_model.setReadOnly(id, true);
	}
	return true;
}

void Controller::removeDocument(DocId id)
{
	_model.remove(id);
	if (_history.remove(id))
		_model.setEditOrder(_history.editHistory());
	_disk.erase(id);
	_statusQueue.erase(id);
	if (_active == id)
		_active = kNoDoc;
}

void Controller::refreshPath(DocId id)
{
	bool ok = false;
	const std::wstring path = _api.fullPath(id, &ok);
	if (ok)
		_model.setPath(id, path);
}

void Controller::resetDiskBaseline(DocId id)
{
	const Document* d = _model.find(id);
	if (!d)
		return;
	if (d->untitled)
	{
		_disk.erase(id);
		_model.setDeletedOnDisk(id, false);
		_model.setChangedOnDisk(id, false);
		_model.setFileTimes(id, 0, 0);
		return;
	}
	const DiskState st = queryDiskState(d->path);
	_disk[id] = Baseline{ st.exists, st.lastWrite };
	bool changed = _model.setChangedOnDisk(id, false);
	changed |= _model.setDeletedOnDisk(id, !st.exists);
	if (st.exists) // the times of a deleted file stay as they were
		changed |= _model.setFileTimes(id, st.created, st.lastWrite);
	if (changed)
		refreshState();
}

void Controller::checkDisk(DocId id)
{
	const Document* d = _model.find(id);
	if (!d || d->untitled)
		return;
	const DiskState st = queryDiskState(d->path);
	bool changed = false;
	if (!st.exists)
	{
		changed |= _model.setDeletedOnDisk(id, true);
		changed |= _model.setChangedOnDisk(id, false);
	}
	else
	{
		changed |= _model.setDeletedOnDisk(id, false);
		changed |= _model.setLoadFailed(id, false);
		Baseline& b = _disk[id];
		if (!b.known)
			b = Baseline{ true, st.lastWrite };
		else if (b.lastWrite != st.lastWrite)
			changed |= _model.setChangedOnDisk(id, true);
		changed |= _model.setFileTimes(id, st.created, st.lastWrite);
	}
	if (changed)
		refreshState();
}

void Controller::pollDisk()
{
	if (!_ready || _shuttingDown || _busy || _model.empty())
		return;
	const auto& docs = _model.documents();
	const size_t n = docs.size();
	const size_t count = std::min(n, kPollBudget);
	std::vector<DocId> ids;
	ids.reserve(count);
	for (size_t k = 0; k < count; ++k)
	{
		const Document& d = *docs[(_pollCursor + k) % n];
		if (d.untitled)
			continue;
		// Network paths can block for a long time when unreachable: only the
		// active document is checked there (Notepad++ checks it too).
		if (isNetworkPath(d.path) && d.id != _active)
			continue;
		ids.push_back(d.id);
	}
	_pollCursor = (_pollCursor + count) % n;
	for (DocId id : ids)
		checkDisk(id);
}

void Controller::queueStatusCheck(DocId id)
{
	_statusQueue.insert(id);
	if (!_statusPosted && _msgWnd)
	{
		_statusPosted = true;
		::PostMessageW(_msgWnd, WM_DP_STATUSCHECK, 0, 0);
	}
}

void Controller::processStatusChecks()
{
	_statusPosted = false;
	if (!_ready || _shuttingDown)
	{
		_statusQueue.clear();
		return;
	}
	bool changed = false;
	for (DocId id : _statusQueue)
	{
		if (!_model.contains(id))
			continue;
		switch (_api.tabIconStatus(id))
		{
			case TabIconStatus::Saved:
				changed |= _model.setModified(id, false);
				break;
			case TabIconStatus::Unsaved:
				changed |= _model.setModified(id, true);
				break;
			default:
				break; // read-only / monitoring icons do not tell the dirty state
		}
	}
	_statusQueue.clear();
	if (changed)
		refreshState();
}

void Controller::scheduleReconcile()
{
	// A 0 ms timer fires only when the message queue is empty, i.e. after a
	// session load has opened all its files: the new buffers are applied in
	// one batch, like Kate does.
	if (_msgWnd && !_reconcilePending)
	{
		_reconcilePending = true;
		::SetTimer(_msgWnd, kTimerReconcile, 0, nullptr);
	}
}

void Controller::reconcile()
{
	_reconcilePending = false;
	if (!_ready || _shuttingDown)
		return;
	_visibleViews = _api.visibleViews();
	const std::vector<DocId> ids = _api.allBuffers();
	const std::unordered_set<DocId> present(ids.begin(), ids.end());

	std::vector<DocId> gone;
	for (const auto& d : _model.documents())
		if (!present.count(d->id))
			gone.push_back(d->id);
	bool changed = !gone.empty();
	for (DocId id : gone)
		removeDocument(id);

	for (DocId id : ids)
	{
		if (!_model.contains(id))
			changed |= addDocument(id);
	}
	// `ids` is in tab order (main view, then the other view): Tab Order follows
	// it. A moved tab arrives here through NPPN_DOCORDERCHANGED.
	_model.setTabOrder(ids);
	const DocId cur = _api.currentBuffer();
	if (cur != _active && !_busy)
		setActive(cur);
	if (changed)
		refreshPane(kRefreshRows | kRefreshSelection);
	else
		refreshPane(kRefreshRows);
}

void Controller::setActive(DocId id)
{
	_active = id;
	if (_busy)
		return;
	if (_history.touchView(id) && _settings.shadingEnabled)
		refreshPane(kRefreshRepaint);
	refreshPane(kRefreshSelection);
}

void Controller::endBusy()
{
	const DocId cur = _api.currentBuffer();
	if (!_model.contains(cur))
		addDocument(cur);
	setActive(cur);
	refreshPane(kRefreshRows | kRefreshSelection | kRefreshRepaint);
}

LRESULT Controller::onMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg)
	{
		case WM_TIMER:
			if (wParam == kTimerReconcile)
			{
				::KillTimer(hwnd, kTimerReconcile);
				if (_busy)
				{
					_reconcilePending = false;
					scheduleReconcile();
				}
				else
				{
					reconcile();
				}
				return 0;
			}
			if (wParam == kTimerPollDisk)
			{
				pollDisk();
				return 0;
			}
			break;
		case WM_DP_STATUSCHECK:
			processStatusChecks();
			return 0;
		default:
			break;
	}
	return ::DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// Panel
// ---------------------------------------------------------------------------

void Controller::ensurePanel()
{
	if (!_pane)
	{
		_pane = std::make_unique<DocumentPaneDlg>(*this);
		_pane->createPanel(_funcItems[kCmdShowPane]._cmdID, kCmdShowPane);
	}
}

void Controller::refreshPane(unsigned flags)
{
	if (_pane)
		_pane->requestRefresh(flags);
}

void Controller::refreshState()
{
	refreshPane(_settings.sort.order == SortOrder::LastEdit ? kRefreshRepaint | kRefreshRows : kRefreshRepaint);
}

void Controller::noteUserEdit(DocId id)
{
	bool moved = _model.noteEdit(id, currentFileTime());
	if (_history.touchEdit(id, ::GetTickCount64()))
	{
		moved |= _model.setEditOrder(_history.editHistory());
		if (_settings.shadingEnabled)
			refreshPane(kRefreshRepaint);
	}
	// With Last Edit the row moves up: keep it in view.
	if (moved && _settings.sort.order == SortOrder::LastEdit)
		refreshPane(kRefreshRows | kRefreshSelection);
}

void Controller::updateMenuCheck()
{
	const bool visible = _pane && _pane->isPanelVisible();
	_api.setMenuItemCheck(_funcItems[kCmdShowPane]._cmdID, visible);
}

void Controller::togglePanel()
{
	const bool visible = _pane && _pane->isPanelVisible();
	showPanel(!visible);
}

void Controller::showPanel(bool show)
{
	if (show)
		ensurePanel();
	if (_pane)
		_pane->showPanel(show);
	updateMenuCheck();
	if (_ready && !_shuttingDown && _settings.panelVisible != show)
	{
		_settings.panelVisible = show;
		saveSettings();
	}
	if (show)
		refreshPane(kRefreshRows | kRefreshSelection | kRefreshRepaint);
}

void Controller::onPanelHiddenByUser()
{
	// DMN_CLOSE arrives before the docking manager hides the window.
	_api.setMenuItemCheck(_funcItems[kCmdShowPane]._cmdID, false);
	if (_ready && !_shuttingDown && _settings.panelVisible)
	{
		_settings.panelVisible = false;
		saveSettings();
	}
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------

void Controller::previousDocument()
{
	if (!_ready)
		return;
	_list.rebuildIfNeeded();
	const DocId target = _list.previous(_api.currentBuffer());
	if (target != kNoDoc)
		_api.activate(target);
}

void Controller::nextDocument()
{
	if (!_ready)
		return;
	_list.rebuildIfNeeded();
	const DocId target = _list.next(_api.currentBuffer());
	if (target != kNoDoc)
		_api.activate(target);
}

void Controller::showActiveDocument()
{
	if (!_ready)
		return;
	showPanel(true);
	if (_pane)
		_pane->showActiveAndFocus();
}

void Controller::filterDocuments()
{
	if (!_ready)
		return;
	showPanel(true);
	if (_pane)
		_pane->focusFilter();
}

void Controller::onInteropMessage(long msg, void* info)
{
	using namespace interop;
	if (!info)
		return;
	switch (msg)
	{
		case kDpMsgGetVersion:
		{
			auto* v = static_cast<InteropVersion*>(info);
			if (v->structSize >= sizeof(InteropVersion))
				v->version = kInteropVersion;
			break;
		}
		case kDpMsgGetDocuments:
		{
			auto* r = static_cast<DocumentEnumRequest*>(info);
			if (r->structSize < sizeof(DocumentEnumRequest) || !r->onDocument || !_ready || _shuttingDown)
				break;
			// The panel's order, without the panel's filter.
			for (DocId id : sortedDocuments(_model, _list.sortOptions()))
			{
				const Document* d = _model.find(id);
				if (!d)
					continue;
				DocumentInfo di;
				di.bufferId = id;
				di.displayName = d->displayName.c_str();
				di.fileName = d->fileName.c_str();
				di.path = d->path.c_str();
				di.folder = d->folder.c_str();
				di.flags = (d->modified ? kDocModified : 0u) | (d->readOnly ? kDocReadOnly : 0u) |
				           (d->untitled ? kDocUntitled : 0u) | (d->isUnavailable() ? kDocUnavailable : 0u) |
				           (id == _active ? kDocActive : 0u);
				r->onDocument(r->context, &di);
				++r->count;
			}
			break;
		}
		case kDpMsgActivate:
		{
			auto* a = static_cast<ActivateRequest*>(info);
			if (a->structSize < sizeof(ActivateRequest) || !_ready || _shuttingDown)
				break;
			const auto id = static_cast<DocId>(a->bufferId);
			if (_model.contains(id))
			{
				activateDocument(id);
				a->done = 1;
			}
			break;
		}
		default:
			break;
	}
}

void Controller::activateDocument(DocId id)
{
	if (id == kNoDoc)
		return;
	if (id != _api.currentBuffer())
		_api.activate(id);
	_api.focusEditor();
}

bool Controller::closeEverywhere(DocId id)
{
	// IDM_FILE_CLOSE closes the active document of the current view. A document
	// cloned into both views is closed in each of them.
	for (int attempt = 0; attempt < 3; ++attempt)
	{
		const DocPos p = _api.position(id, _api.currentView());
		if (!p.valid())
			return true;
		if (!_api.activateInView(id, p.view))
			return false;
		_api.menuCommand(IDM_FILE_CLOSE);
		const DocPos q = _api.position(id, p.view);
		if (q.valid() && q.view == p.view)
			return false; // the user cancelled Notepad++'s "Save changes?" question
	}
	return !_api.bufferExists(id);
}

void Controller::restoreActive(DocId prev, int prevView)
{
	if (prev == kNoDoc || !_api.bufferExists(prev))
		return;
	if (_api.currentBuffer() == prev)
		return;
	if (!_api.activateInView(prev, prevView))
		_api.activate(prev);
}

bool Controller::closeDocument(DocId id)
{
	const DocId prev = _api.currentBuffer();
	const int prevView = _api.currentView();
	bool closed = false;
	{
		BusyScope busy(*this);
		closed = closeEverywhere(id);
		if (prev != id)
			restoreActive(prev, prevView);
	}
	_api.focusEditor();
	return closed;
}

void Controller::closeOtherDocuments(DocId keep)
{
	const DocId prev = _api.currentBuffer();
	const int prevView = _api.currentView();
	_list.rebuildIfNeeded();
	std::vector<DocId> targets;
	for (DocId id : sortedDocuments(_model, _list.sortOptions()))
		if (id != keep)
			targets.push_back(id);
	{
		BusyScope busy(*this);
		for (DocId id : targets)
			if (!closeEverywhere(id))
				break; // the user cancelled one of Notepad++'s questions
		restoreActive(prev, prevView);
	}
	_api.focusEditor();
}

void Controller::closeDocuments(const std::vector<DocId>& requested)
{
	if (!_ready)
		return;
	std::vector<DocId> ids;
	for (DocId id : requested)
		if (_model.contains(id))
			ids.push_back(id);
	if (ids.empty())
		return;
	if (ids.size() == 1)
	{
		closeDocument(ids.front());
		return;
	}

	const DocId prev = _api.currentBuffer();
	const int prevView = _api.currentView();
	{
		BusyScope busy(*this);

		// The documents Notepad++ would ask about: modified ones and untitled
		// ones with text. Untitled documents are activated briefly to read their
		// length (no API for background documents). If the modified flag of a
		// saved file is stale, Notepad++ still asks itself when it is closed.
		std::vector<DocId> unsaved;
		std::unordered_set<DocId> unsavedSet;
		for (DocId id : ids)
		{
			const Document* d = _model.find(id);
			if (!d)
				continue;
			bool ask = d->modified;
			if (d->untitled && _api.activate(id))
				ask = _api.sciCurrent(SCI_GETLENGTH) != 0;
			if (ask)
			{
				unsaved.push_back(id);
				unsavedSet.insert(id);
			}
		}
		restoreActive(prev, prevView);

		CloseUntitledDlg::Choice choice = CloseUntitledDlg::Choice::Discard;
		if (!unsaved.empty())
		{
			std::vector<std::wstring> names;
			for (DocId id : unsaved)
				if (const Document* d = _model.find(id))
					names.push_back(d->untitled ? d->displayName : d->path);
			choice = CloseUntitledDlg::ask(_hInst, _api, names, str::CloseSelectedTitle, str::CloseSelectedText);
			if (choice == CloseUntitledDlg::Choice::Cancel)
				return; // close nothing
		}

		for (DocId id : ids)
		{
			if (!_model.contains(id) || !_api.bufferExists(id))
				continue;
			if (unsavedSet.count(id))
			{
				if (!_api.activate(id))
					continue;
				const bool untitled = _model.find(id)->untitled;
				if (choice == CloseUntitledDlg::Choice::Save)
				{
					if (untitled)
					{
						_api.menuCommand(IDM_FILE_SAVEAS);
						refreshPath(id);
						const Document* d = _model.find(id);
						if (!d || d->untitled)
							break; // the user cancelled the Save As dialog: stop here
					}
					else
					{
						_api.menuCommand(IDM_FILE_SAVE); // if it fails, Notepad++ asks on close
					}
				}
				else if (untitled)
				{
					// Same as Close Untitled Documents: an empty untitled document
					// closes without a question.
					_api.sciCurrent(SCI_SETREADONLY, FALSE);
					_api.sciCurrent(SCI_CLEARALL);
					_api.sciCurrent(SCI_SETSAVEPOINT);
				}
				else if (!_api.reloadBuffer(id, false))
				{
					// Discard a file's changes by reloading it from disk (no
					// question). If that fails (file gone), mark it saved.
					_api.sciCurrent(SCI_SETSAVEPOINT);
				}
			}
			if (!closeEverywhere(id))
				break; // the user cancelled one of Notepad++'s questions
		}
		restoreActive(prev, prevView);
	}
	_api.focusEditor();
}

void Controller::closeUntitledDocuments()
{
	if (!_ready)
		return;
	std::vector<DocId> untitled;
	for (DocId id : sortedDocuments(_model, SortOptions{ SortOrder::OpeningOrder, false }))
		if (const Document* d = _model.find(id); d && d->untitled)
			untitled.push_back(id);
	if (untitled.empty())
		return;

	const DocId prev = _api.currentBuffer();
	const int prevView = _api.currentView();
	BusyScope busy(*this);

	// Notepad++ has no API for the length of a background document, so each
	// untitled document is activated briefly to read it.
	std::vector<DocId> empty, withText;
	for (DocId id : untitled)
	{
		if (!_api.activate(id))
			continue;
		const auto len = _api.sciCurrent(SCI_GETLENGTH);
		(len == 0 ? empty : withText).push_back(id);
	}
	restoreActive(prev, prevView);

	CloseUntitledDlg::Choice choice = CloseUntitledDlg::Choice::Discard;
	if (!withText.empty())
	{
		std::vector<std::wstring> names;
		for (DocId id : withText)
			if (const Document* d = _model.find(id))
				names.push_back(d->displayName);
		choice = CloseUntitledDlg::ask(_hInst, _api, names, str::CloseUntitledTitle, str::CloseUntitledText);
		if (choice == CloseUntitledDlg::Choice::Cancel)
			return; // close nothing
	}

	for (DocId id : empty)
		closeEverywhere(id); // Notepad++ closes empty untitled documents without asking

	for (DocId id : withText)
	{
		if (!_api.activate(id))
			continue;
		if (choice == CloseUntitledDlg::Choice::Save)
		{
			_api.menuCommand(IDM_FILE_SAVEAS);
			refreshPath(id);
			const Document* d = _model.find(id);
			if (!d || d->untitled)
				break; // the user cancelled the Save As dialog: stop here
			if (!closeEverywhere(id))
				break;
		}
		else
		{
			// Discard: empty the document first. Notepad++ closes an untitled
			// document of length 0 without asking (Notepad_plus::fileClose), so
			// it does not ask again for each one. Setting only the save point is
			// not enough: Notepad++ keeps documents restored from a session
			// snapshot dirty when there is nothing to undo.
			_api.sciCurrent(SCI_SETREADONLY, FALSE);
			_api.sciCurrent(SCI_CLEARALL);
			_api.sciCurrent(SCI_SETSAVEPOINT);
			closeEverywhere(id);
		}
	}
	restoreActive(prev, prevView);
}

void Controller::runOnDocument(DocId id, int nppMenuCmd, bool returnToPrevious)
{
	const DocId prev = _api.currentBuffer();
	const int prevView = _api.currentView();
	{
		BusyScope busy(*this);
		if (id != prev && !_api.activate(id))
			return;
		_api.menuCommand(nppMenuCmd);
		if (returnToPrevious && prev != id)
			restoreActive(prev, prevView);
	}
	_api.focusEditor();
}

void Controller::openDialogFrom(DocId id)
{
	// Activating the document first makes Notepad++'s Open dialog start in its
	// folder (with the default "Follow current document" setting).
	const DocId prev = _api.currentBuffer();
	const int prevView = _api.currentView();
	{
		BusyScope busy(*this);
		if (id != prev && !_api.activate(id))
			return;
		_api.menuCommand(IDM_FILE_OPEN);
		if (_api.currentBuffer() == id && prev != id)
			restoreActive(prev, prevView); // nothing was opened
	}
	_api.focusEditor();
}

void Controller::copyLocation(DocId id)
{
	if (const Document* d = _model.find(id))
		copyTextToClipboard(_api.npp(), d->path);
}

void Controller::renameDocument(DocId id)
{
	runOnDocument(id, IDM_FILE_RENAME, false);
	refreshPath(id);
	resetDiskBaseline(id);
	refreshPane(kRefreshRows | kRefreshSelection);
}

void Controller::deleteDocument(DocId id)
{
	runOnDocument(id, IDM_FILE_DELETE, true);
	scheduleReconcile();
}

void Controller::reloadDocument(DocId id)
{
	if (_api.reloadBuffer(id, true))
	{
		resetDiskBaseline(id);
		queueStatusCheck(id);
	}
}

void Controller::openContainingFolderOf(DocId id)
{
	if (const Document* d = _model.find(id); d && !d->untitled)
	{
		if (!openContainingFolder(d->path))
			::MessageBeep(MB_ICONWARNING);
	}
}

void Controller::printDocument(DocId id)
{
	runOnDocument(id, IDM_FILE_PRINT, true);
}

void Controller::toolbarCommand(int nppMenuCmd)
{
	_api.menuCommand(nppMenuCmd);
	_api.focusEditor();
}

void Controller::openFiles(const std::vector<std::wstring>& files)
{
	for (const auto& f : files)
		_api.openFile(f);
}

void Controller::setFilterText(const std::wstring& text)
{
	_list.setFilterText(text);
	refreshPane(kRefreshRows | kRefreshSelection);
}

void Controller::setSortOrder(SortOrder order)
{
	if (_settings.sort.order == order)
		return;
	_settings.sort.order = order;
	if (order == SortOrder::TabOrder)
		_model.setTabOrder(_api.allBuffers());
	_list.setSortOptions(_settings.sort);
	saveSettings();
	refreshPane(kRefreshRows | kRefreshSelection);
}

void Controller::setUntitledFirst(bool on)
{
	if (_settings.sort.untitledFirst == on)
		return;
	_settings.sort.untitledFirst = on;
	_list.setSortOptions(_settings.sort);
	saveSettings();
	refreshPane(kRefreshRows | kRefreshSelection);
}

void Controller::clearHistory()
{
	_history.clear();
	_model.setEditOrder(_history.editHistory());
	refreshState(); // Last Edit goes by the files' times now
}

bool Controller::canReorderRows() const noexcept
{
	return _settings.sort.order == SortOrder::CustomSorting || _settings.sort.order == SortOrder::TabOrder;
}

std::pair<int, int> Controller::dropRange(DocId moved) const
{
	const int n = static_cast<int>(_list.displayCount());
	if (_settings.sort.order != SortOrder::TabOrder)
		return { 0, n };

	// The list shows the main view's tabs first, then the other view's. A tab
	// can only be moved along its own tab bar, so the row stays in its block.
	std::unordered_set<DocId> main;
	if (_api.viewVisible(MAIN_VIEW))
	{
		const int count = _api.documentCount(MAIN_VIEW);
		for (int i = 0; i < count; ++i)
			main.insert(_api.bufferAt(MAIN_VIEW, i));
	}
	const bool movedInMain = main.count(moved) != 0;
	int first = -1;
	int last = -1;
	for (int row = 0; row < n; ++row)
	{
		const DocId id = _list.displayAt(static_cast<size_t>(row));
		if (id == kNoDoc || (main.count(id) != 0) != movedInMain)
			continue;
		if (first < 0)
			first = row;
		last = row;
	}
	if (first < 0)
		return { 0, n };
	return { first, last + 1 };
}

void Controller::moveDocumentBefore(DocId moved, DocId before)
{
	if (_settings.sort.order == SortOrder::TabOrder)
	{
		moveTabBefore(moved, before);
		return;
	}
	if (_model.moveBefore(moved, before))
	{
		saveSettings();
		refreshPane(kRefreshRows | kRefreshSelection);
	}
}

void Controller::moveTabBefore(DocId moved, DocId before)
{
	// The tab the list shows for the document: the main view's when it is in both views.
	const DocPos from = _api.position(moved, MAIN_VIEW);
	if (!from.valid())
		return;
	const int count = _api.documentCount(from.view);
	int beforeIndex = count; // the end of the tab bar
	if (before != kNoDoc)
	{
		const DocPos b = _api.position(before, from.view);
		if (b.valid() && b.view == from.view)
			beforeIndex = b.index;
		else if (from.view != MAIN_VIEW)
			beforeIndex = 0; // dropped in front of a row of the main view
	}
	const int steps = tabDropTarget(from.index, beforeIndex, count) - from.index;
	if (steps == 0)
		return;

	// Notepad++ has no "move tab to index": the active tab is moved one place
	// at a time with its own commands.
	const DocId prev = _api.currentBuffer();
	const int prevView = _api.currentView();
	{
		BusyScope busy(*this);
		if (!_api.activateInView(moved, from.view))
			return;
		const int cmd = steps > 0 ? IDM_VIEW_TAB_MOVEFORWARD : IDM_VIEW_TAB_MOVEBACKWARD;
		for (int i = 0; i < (steps > 0 ? steps : -steps); ++i)
			_api.menuCommand(cmd);
		restoreActive(prev, prevView);
	}
	_model.setTabOrder(_api.allBuffers());
	refreshPane(kRefreshRows | kRefreshSelection);
	_api.focusEditor();
}

void Controller::saveDocuments(const std::vector<DocId>& ids)
{
	if (!_ready)
		return;
	const DocId prev = _api.currentBuffer();
	const int prevView = _api.currentView();
	{
		BusyScope busy(*this);
		for (DocId id : ids)
		{
			if (!_model.contains(id) || !_api.activate(id))
				continue;
			// Notepad++ saves only what has unsaved changes. An untitled document
			// gets its Save As dialog; an untouched one has nothing to save.
			const bool untitled = _model.find(id)->untitled;
			const bool dirty = _api.sciCurrent(SCI_GETMODIFY) != 0;
			if (untitled && !dirty)
				continue;
			_api.menuCommand(IDM_FILE_SAVE);
			if (untitled)
			{
				refreshPath(id);
				const Document* d = _model.find(id);
				if (!d || d->untitled)
					break; // the user cancelled the Save As dialog: stop here
			}
		}
		restoreActive(prev, prevView);
	}
	_api.focusEditor();
}

void Controller::copyLocations(const std::vector<DocId>& ids)
{
	std::wstring text;
	for (DocId id : ids)
	{
		const Document* d = _model.find(id);
		if (!d)
			continue;
		if (!text.empty())
			text += L"\r\n";
		text += d->path;
	}
	if (!text.empty())
		copyTextToClipboard(_api.npp(), text);
}

void Controller::moveToOtherView(const std::vector<DocId>& ids)
{
	if (!_ready)
		return;
	const DocId prev = _api.currentBuffer();
	const int prevView = _api.currentView();
	{
		BusyScope busy(*this);

		// When a document arrives in a view whose only document is untitled and
		// unchanged, Notepad++ closes that one (Notepad_plus::loadBufferIntoView:
		// meant for the empty "new 1" of a fresh view). An empty new document
		// that is shown there, such as the one this command has just moved,
		// would disappear when the next one follows. It is kept by giving it an
		// unsaved change for the duration, which is taken back at the end.
		struct Kept
		{
			DocId id;
			int view;
			bool hadHistory;
		};
		std::vector<Kept> kept;
		_ownEdit = true;
		for (DocId id : ids)
		{
			if (!_model.contains(id) || !_api.activate(id))
				continue;
			const int target = _api.currentView() == MAIN_VIEW ? SUB_VIEW : MAIN_VIEW;
			if (_api.viewVisible(target) && _api.documentCount(target) == 1)
			{
				const DocId lone = _api.bufferAt(target, 0);
				const Document* d = _model.find(lone);
				if (lone != id && d && d->untitled && _api.sci(target, SCI_GETMODIFY) == 0 &&
				    _api.sci(target, SCI_GETREADONLY) == 0)
				{
					const bool hadHistory = _api.sci(target, SCI_CANUNDO) != 0 || _api.sci(target, SCI_CANREDO) != 0;
					_api.sci(target, SCI_INSERTTEXT, 0, reinterpret_cast<LPARAM>(" "));
					kept.push_back(Kept{ lone, target, hadHistory });
				}
			}
			_api.menuCommand(IDM_VIEW_GOTO_ANOTHER_VIEW);
		}
		for (const Kept& k : kept)
		{
			if (!_api.activateInView(k.id, k.view))
				continue;
			_api.sci(k.view, SCI_UNDO); // back at the save point: unchanged again
			if (!k.hadHistory)
				_api.sci(k.view, SCI_EMPTYUNDOBUFFER); // nothing to redo either
		}
		_ownEdit = false;
		restoreActive(prev, prevView);
	}
	scheduleReconcile(); // a view may have been shown or hidden, and the tab order changed
	_api.focusEditor();
}

std::optional<COLORREF> Controller::rowShade(DocId id, COLORREF listBack) const
{
	if (!_settings.shadingEnabled)
		return std::nullopt;
	const auto c = _history.viewTint(id, listBack, _settings.effectiveViewShade(listBack));
	if (!c)
		return std::nullopt;
	return static_cast<COLORREF>(*c);
}

std::optional<COLORREF> Controller::rowEditBar(DocId id, COLORREF listBack) const
{
	if (!_settings.shadingEnabled)
		return std::nullopt;
	const auto c = _history.editBar(id, listBack, _settings.effectiveEditBar(listBack));
	if (!c)
		return std::nullopt;
	return static_cast<COLORREF>(*c);
}

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

void Controller::openSettings()
{
	SettingsDlg::show(_hInst, *this);
}

void Controller::openAbout()
{
	AboutDlg::show(_hInst, _api);
}

void Controller::applySettings(const Settings& s)
{
	const bool layout = s.showToolbar != _settings.showToolbar;
	_settings.shadingEnabled = s.shadingEnabled;
	_settings.viewShade = s.viewShade;
	_settings.editShade = s.editShade;
	_settings.sort = s.sort;
	_settings.showToolbar = s.showToolbar;
	_settings.closeButtonOnHover = s.closeButtonOnHover;
	_settings.middleClickCloses = s.middleClickCloses;
	_list.setSortOptions(_settings.sort);
	saveSettings();
	refreshPane(kRefreshRows | kRefreshSelection | kRefreshRepaint | (layout ? kRefreshLayout : 0u));
}

void Controller::captureState(bool withVisibility)
{
	if (!_ready)
		return;
	if (withVisibility)
		_settings.panelVisible = _pane && _pane->isPanelVisible();
	_settings.customOrder = _model.customOrderKeys();
	auto keys = [this](const std::deque<DocId>& h) {
		std::vector<std::wstring> out;
		for (DocId id : h)
			if (const Document* d = _model.find(id))
				out.push_back(DocumentModel::keyOf(*d));
		return out;
	};
	_settings.viewHistory = keys(_history.viewHistory());
	_settings.editHistory = keys(_history.editHistory());
	_settings.editTimes.clear();
	for (const auto& d : _model.documents())
		if (d->modified && d->editTime != 0)
			_settings.editTimes.emplace_back(d->editTime, DocumentModel::keyOf(*d));
}

void Controller::restoreHistories()
{
	auto ids = [this](const std::vector<std::wstring>& keys) {
		std::vector<DocId> out;
		for (const auto& k : keys)
			if (const DocId id = _model.findByKey(k); id != kNoDoc)
				out.push_back(id);
		return out;
	};
	_history.setHistories(ids(_settings.viewHistory), ids(_settings.editHistory));
	_model.setEditOrder(_history.editHistory());
	// For documents that come back with their unsaved changes. A saved document
	// ignores it: its file has the time (Document::lastEdit).
	for (const auto& [time, key] : _settings.editTimes)
		_model.noteEdit(_model.findByKey(key), time);
}

void Controller::saveSettings()
{
	if (_ready && !_shuttingDown)
		captureState(false);
	_settings.save(settingsFile());
}

} // namespace dp
