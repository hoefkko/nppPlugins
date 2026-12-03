// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// OLE drag and drop for the list:
//  - rows are dragged with DoDragDrop, so a saved document can be dropped on
//    Explorer or another program (CF_HDROP);
//  - the list is a drop target, for reordering rows (Custom Sorting) and for
//    opening files dropped from Explorer.

#pragma once

#include <windows.h>
#include <ole2.h>

#include <functional>
#include <string>
#include <vector>

namespace dp {

class DropSource final : public IDropSource
{
public:
	// QueryInterface/AddRef/Release
	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override;
	ULONG STDMETHODCALLTYPE AddRef() override;
	ULONG STDMETHODCALLTYPE Release() override;
	// IDropSource
	HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL escapePressed, DWORD keyState) override;
	HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD effect) override;

	// While the pointer is over our own list (reordering), show the normal arrow.
	bool overOwnList = false;

private:
	LONG _refs = 1;
};

// Callbacks the list's drop target uses.
struct ListDropCallbacks
{
	// Internal drag over the list at a client point. Returns true if the rows
	// can be reordered (and draws the insertion marker).
	std::function<bool(POINT clientPt)> internalOver;
	std::function<void()> internalLeave;
	std::function<void(POINT clientPt)> internalDrop;
	// True while a row drag started by this list is running.
	std::function<bool()> isInternalDrag;
	// Files dropped from outside.
	std::function<void(const std::vector<std::wstring>&)> dropFiles;
};

class ListDropTarget final : public IDropTarget
{
public:
	ListDropTarget(HWND list, ListDropCallbacks callbacks) : _list(list), _cb(std::move(callbacks)) {}

	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override;
	ULONG STDMETHODCALLTYPE AddRef() override;
	ULONG STDMETHODCALLTYPE Release() override;

	HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data, DWORD keyState, POINTL pt, DWORD* effect) override;
	HRESULT STDMETHODCALLTYPE DragOver(DWORD keyState, POINTL pt, DWORD* effect) override;
	HRESULT STDMETHODCALLTYPE DragLeave() override;
	HRESULT STDMETHODCALLTYPE Drop(IDataObject* data, DWORD keyState, POINTL pt, DWORD* effect) override;

	DropSource* activeSource = nullptr; // set while our own drag runs

private:
	POINT toClient(POINTL pt) const;
	DWORD internalEffect(POINTL pt, DWORD allowed);

	LONG _refs = 1;
	HWND _list;
	ListDropCallbacks _cb;
	bool _hasFiles = false;
};

// Files in a CF_HDROP data object.
std::vector<std::wstring> filesFromDataObject(IDataObject* data);

} // namespace dp
