// Document Pane plugin for Notepad++
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "DragDrop.h"

#include <shellapi.h>

namespace dp {

// ---- DropSource -------------------------------------------------------------

HRESULT DropSource::QueryInterface(REFIID riid, void** ppv)
{
	if (!ppv)
		return E_POINTER;
	if (riid == IID_IUnknown || riid == IID_IDropSource)
	{
		*ppv = static_cast<IDropSource*>(this);
		AddRef();
		return S_OK;
	}
	*ppv = nullptr;
	return E_NOINTERFACE;
}

ULONG DropSource::AddRef()
{
	return static_cast<ULONG>(::InterlockedIncrement(&_refs));
}

ULONG DropSource::Release()
{
	const LONG n = ::InterlockedDecrement(&_refs);
	if (n == 0)
		delete this;
	return static_cast<ULONG>(n);
}

HRESULT DropSource::QueryContinueDrag(BOOL escapePressed, DWORD keyState)
{
	if (escapePressed)
		return DRAGDROP_S_CANCEL;
	if (!(keyState & MK_LBUTTON))
		return DRAGDROP_S_DROP;
	return S_OK;
}

HRESULT DropSource::GiveFeedback(DWORD effect)
{
	if (overOwnList && effect != DROPEFFECT_NONE)
	{
		::SetCursor(::LoadCursorW(nullptr, IDC_ARROW));
		return S_OK;
	}
	return DRAGDROP_S_USEDEFAULTCURSORS;
}

// ---- ListDropTarget -----------------------------------------------------------

HRESULT ListDropTarget::QueryInterface(REFIID riid, void** ppv)
{
	if (!ppv)
		return E_POINTER;
	if (riid == IID_IUnknown || riid == IID_IDropTarget)
	{
		*ppv = static_cast<IDropTarget*>(this);
		AddRef();
		return S_OK;
	}
	*ppv = nullptr;
	return E_NOINTERFACE;
}

ULONG ListDropTarget::AddRef()
{
	return static_cast<ULONG>(::InterlockedIncrement(&_refs));
}

ULONG ListDropTarget::Release()
{
	const LONG n = ::InterlockedDecrement(&_refs);
	if (n == 0)
		delete this;
	return static_cast<ULONG>(n);
}

POINT ListDropTarget::toClient(POINTL pt) const
{
	POINT p{ pt.x, pt.y };
	::ScreenToClient(_list, &p);
	return p;
}

DWORD ListDropTarget::internalEffect(POINTL pt, DWORD allowed)
{
	const bool ok = _cb.internalOver && _cb.internalOver(toClient(pt));
	if (activeSource)
		activeSource->overOwnList = ok;
	if (!ok)
		return DROPEFFECT_NONE;
	return (allowed & DROPEFFECT_MOVE) ? DROPEFFECT_MOVE : (allowed & DROPEFFECT_COPY ? DROPEFFECT_COPY : DROPEFFECT_LINK);
}

HRESULT ListDropTarget::DragEnter(IDataObject* data, DWORD, POINTL pt, DWORD* effect)
{
	if (_cb.isInternalDrag && _cb.isInternalDrag())
	{
		*effect = internalEffect(pt, *effect);
		return S_OK;
	}
	FORMATETC fmt{ CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
	_hasFiles = data && data->QueryGetData(&fmt) == S_OK;
	*effect = _hasFiles ? (*effect & DROPEFFECT_COPY ? DROPEFFECT_COPY : DROPEFFECT_NONE) : DROPEFFECT_NONE;
	return S_OK;
}

HRESULT ListDropTarget::DragOver(DWORD, POINTL pt, DWORD* effect)
{
	if (_cb.isInternalDrag && _cb.isInternalDrag())
	{
		*effect = internalEffect(pt, *effect);
		return S_OK;
	}
	*effect = _hasFiles ? (*effect & DROPEFFECT_COPY ? DROPEFFECT_COPY : DROPEFFECT_NONE) : DROPEFFECT_NONE;
	return S_OK;
}

HRESULT ListDropTarget::DragLeave()
{
	if (activeSource)
		activeSource->overOwnList = false;
	if (_cb.internalLeave)
		_cb.internalLeave();
	_hasFiles = false;
	return S_OK;
}

HRESULT ListDropTarget::Drop(IDataObject* data, DWORD, POINTL pt, DWORD* effect)
{
	if (_cb.isInternalDrag && _cb.isInternalDrag())
	{
		*effect = internalEffect(pt, *effect);
		if (*effect != DROPEFFECT_NONE && _cb.internalDrop)
			_cb.internalDrop(toClient(pt));
		if (_cb.internalLeave)
			_cb.internalLeave();
		// Report "none" so that the source never treats the reorder as a move of the file.
		*effect = DROPEFFECT_NONE;
		return S_OK;
	}
	const auto files = filesFromDataObject(data);
	_hasFiles = false;
	if (files.empty())
	{
		*effect = DROPEFFECT_NONE;
		return S_OK;
	}
	*effect = DROPEFFECT_COPY;
	if (_cb.dropFiles)
		_cb.dropFiles(files);
	return S_OK;
}

std::vector<std::wstring> filesFromDataObject(IDataObject* data)
{
	std::vector<std::wstring> files;
	if (!data)
		return files;
	FORMATETC fmt{ CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
	STGMEDIUM med{};
	if (data->GetData(&fmt, &med) != S_OK)
		return files;
	if (auto drop = static_cast<HDROP>(::GlobalLock(med.hGlobal)))
	{
		const UINT n = ::DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
		for (UINT i = 0; i < n; ++i)
		{
			const UINT len = ::DragQueryFileW(drop, i, nullptr, 0);
			std::wstring f(len + 1, L'\0');
			::DragQueryFileW(drop, i, f.data(), len + 1);
			f.resize(len);
			const DWORD attr = ::GetFileAttributesW(f.c_str());
			if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY))
				files.push_back(f);
		}
		::GlobalUnlock(med.hGlobal);
	}
	::ReleaseStgMedium(&med);
	return files;
}

} // namespace dp
