// Shared code for the Notepad++ plugins in this repository (Document Pane, Command Palette)
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "NppApi.h"

#include <commctrl.h>

#include <unordered_set>

#include "menuCmdID.h"

namespace dp {

int NppApi::viewOfScintilla(HWND hwnd) const noexcept
{
	if (hwnd && hwnd == _data._scintillaMainHandle)
		return MAIN_VIEW;
	if (hwnd && hwnd == _data._scintillaSecondHandle)
		return SUB_VIEW;
	return -1;
}

int NppApi::currentView() const
{
	return static_cast<int>(send(NPPM_GETCURRENTVIEW));
}

DocId NppApi::currentBuffer() const
{
	return static_cast<DocId>(send(NPPM_GETCURRENTBUFFERID));
}

DocId NppApi::visibleBuffer(int view) const
{
	const auto index = static_cast<int>(send(NPPM_GETCURRENTDOCINDEX, 0, view));
	if (index < 0)
		return kNoDoc;
	return bufferAt(view, index);
}

int NppApi::documentCount(int view) const
{
	return static_cast<int>(send(NPPM_GETNBOPENFILES, 0, view == SUB_VIEW ? SECOND_VIEW : PRIMARY_VIEW));
}

bool NppApi::viewVisible(int view) const
{
	// NPPM_GETCURRENTDOCINDEX returns -1 for a hidden view (documented in
	// Notepad_plus_msgs.h); NPPM_GETNBOPENFILES still counts its placeholder.
	return send(NPPM_GETCURRENTDOCINDEX, 0, view == SUB_VIEW ? SUB_VIEW : MAIN_VIEW) != -1;
}

unsigned NppApi::visibleViews() const
{
	return (viewVisible(MAIN_VIEW) ? 1u : 0u) | (viewVisible(SUB_VIEW) ? 2u : 0u);
}

DocId NppApi::bufferAt(int view, int index) const
{
	return static_cast<DocId>(send(NPPM_GETBUFFERIDFROMPOS, static_cast<WPARAM>(index), view));
}

std::vector<DocId> NppApi::allBuffers() const
{
	std::vector<DocId> out;
	std::unordered_set<DocId> seen;
	for (int view : { MAIN_VIEW, SUB_VIEW })
	{
		// Skip a hidden view: its only document is a placeholder that Notepad++
		// shows nowhere (its own Document List skips it too).
		if (!viewVisible(view))
			continue;
		const int n = documentCount(view);
		out.reserve(out.size() + static_cast<size_t>(n > 0 ? n : 0));
		for (int i = 0; i < n; ++i)
		{
			const DocId id = bufferAt(view, i);
			if (id != kNoDoc && seen.insert(id).second)
				out.push_back(id);
		}
	}
	return out;
}

std::wstring NppApi::fullPath(DocId id, bool* ok) const
{
	const auto len = static_cast<int>(send(NPPM_GETFULLPATHFROMBUFFERID, id, 0));
	if (len < 0)
	{
		if (ok)
			*ok = false;
		return std::wstring();
	}
	std::wstring s(static_cast<size_t>(len) + 1, L'\0');
	send(NPPM_GETFULLPATHFROMBUFFERID, id, reinterpret_cast<LPARAM>(s.data()));
	s.resize(static_cast<size_t>(len));
	if (ok)
		*ok = true;
	return s;
}

bool NppApi::bufferExists(DocId id) const
{
	return static_cast<int>(send(NPPM_GETPOSFROMBUFFERID, id, MAIN_VIEW)) != -1;
}

DocPos NppApi::position(DocId id, int priorityView) const
{
	const auto pos = static_cast<int>(send(NPPM_GETPOSFROMBUFFERID, id, priorityView));
	if (pos == -1)
		return DocPos{};
	// VIEW in the 2 highest bits, INDEX in the other 30.
	const auto u = static_cast<unsigned>(pos);
	return DocPos{ static_cast<int>(u >> 30), static_cast<int>(u & 0x3FFFFFFF) };
}

bool NppApi::activate(DocId id) const
{
	const DocPos p = position(id, currentView());
	if (!p.valid())
		return false;
	return send(NPPM_ACTIVATEDOC, static_cast<WPARAM>(p.view), p.index) != 0;
}

bool NppApi::activateInView(DocId id, int view) const
{
	const DocPos p = position(id, view);
	if (!p.valid() || p.view != view)
		return false;
	return send(NPPM_ACTIVATEDOC, static_cast<WPARAM>(p.view), p.index) != 0;
}

bool NppApi::reloadBuffer(DocId id, bool alert) const
{
	return send(NPPM_RELOADBUFFERID, id, alert ? TRUE : FALSE) != 0;
}

bool NppApi::openFile(const std::wstring& path) const
{
	return send(NPPM_DOOPEN, 0, reinterpret_cast<LPARAM>(path.c_str())) != 0;
}

void NppApi::menuCommand(int cmdId) const
{
	send(NPPM_MENUCOMMAND, 0, cmdId);
}

TabIconStatus NppApi::tabIconStatus(DocId id) const
{
	// Notepad++'s document tab bars are SysTabControl32 children of its main
	// window. Each item's lParam is the buffer ID and its image index is the
	// status icon: 0 = saved, 1 = unsaved (stable across versions), then
	// read-only / monitoring icons whose order changed in 8.7.
	HWND tab = nullptr;
	while ((tab = ::FindWindowExW(npp(), tab, WC_TABCONTROLW, nullptr)) != nullptr)
	{
		const int n = TabCtrl_GetItemCount(tab);
		for (int i = 0; i < n; ++i)
		{
			TCITEMW item{};
			item.mask = TCIF_PARAM | TCIF_IMAGE;
			if (!TabCtrl_GetItem(tab, i, &item))
				continue;
			if (static_cast<DocId>(item.lParam) != id)
				continue;
			switch (item.iImage)
			{
				case 0: return TabIconStatus::Saved;
				case 1: return TabIconStatus::Unsaved;
				case 2: return TabIconStatus::ReadOnly;
				default: return TabIconStatus::Unknown;
			}
		}
	}
	return TabIconStatus::Unknown;
}

LRESULT NppApi::sci(int view, UINT msg, WPARAM w, LPARAM l) const
{
	return ::SendMessageW(scintilla(view), msg, w, l);
}

void NppApi::focusEditor() const
{
	::SetFocus(currentScintilla());
}

std::wstring NppApi::pluginsConfigDir() const
{
	// NPPM_GETPLUGINSCONFIGDIR(strLen, str): returns the needed length when str is NULL.
	// Older versions (before the "call twice" protocol) return FALSE for a NULL
	// buffer, so always offer a buffer that is large enough for any path.
	auto len = static_cast<int>(send(NPPM_GETPLUGINSCONFIGDIR, 0, 0));
	if (len < 32767)
		len = 32767;
	std::wstring s(static_cast<size_t>(len) + 1, L'\0');
	send(NPPM_GETPLUGINSCONFIGDIR, s.size(), reinterpret_cast<LPARAM>(s.data()));
	s.resize(wcslen(s.c_str()));
	return s;
}

bool NppApi::isDarkMode() const
{
	return send(NPPM_ISDARKMODEENABLED) != 0;
}

bool NppApi::darkColors(NppDarkColors& out) const
{
	return send(NPPM_GETDARKMODECOLORS, sizeof(NppDarkColors), reinterpret_cast<LPARAM>(&out)) != 0;
}

ULONG NppApi::darkModeSubclassAndTheme(ULONG flags, HWND hwnd) const
{
	return static_cast<ULONG>(send(NPPM_DARKMODESUBCLASSANDTHEME, flags, reinterpret_cast<LPARAM>(hwnd)));
}

void NppApi::setMenuItemCheck(int cmdId, bool checked) const
{
	send(NPPM_SETMENUITEMCHECK, static_cast<WPARAM>(cmdId), checked ? TRUE : FALSE);
}

void NppApi::addToolbarIcon(int cmdId, HBITMAP bmp, HICON icon, HICON iconDark) const
{
	toolbarIconsWithDarkMode icons{ bmp, icon, iconDark };
	send(NPPM_ADDTOOLBARICON_FORDARKMODE, static_cast<WPARAM>(cmdId), reinterpret_cast<LPARAM>(&icons));
}

void NppApi::registerDockingDialog(tTbData& data) const
{
	send(NPPM_DMMREGASDCKDLG, 0, reinterpret_cast<LPARAM>(&data));
}

void NppApi::updateDockingDialog(HWND hwnd) const
{
	send(NPPM_DMMUPDATEDISPINFO, 0, reinterpret_cast<LPARAM>(hwnd));
}

void NppApi::showDockingDialog(HWND hwnd, bool show) const
{
	send(show ? NPPM_DMMSHOW : NPPM_DMMHIDE, 0, reinterpret_cast<LPARAM>(hwnd));
}

void NppApi::addModelessDialog(HWND hwnd, bool add) const
{
	send(NPPM_MODELESSDIALOG, add ? MODELESSDIALOGADD : MODELESSDIALOGREMOVE, reinterpret_cast<LPARAM>(hwnd));
}

unsigned NppApi::nppVersion() const
{
	return static_cast<unsigned>(send(NPPM_GETNPPVERSION, TRUE, 0));
}

} // namespace dp
