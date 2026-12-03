// Shared code for the Notepad++ plugins in this repository (Document Pane, Command Palette)
// Copyright (C) 2026 Document Pane contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Messages another plugin can send to Document Pane through Notepad++:
//
//   CommunicationInfo ci{ kDpMsgGetDocuments, L"CommandPalette.dll", &request };
//   ::SendMessage(nppHandle, NPPM_MSGTOPLUGIN,
//                 reinterpret_cast<WPARAM>(kDocumentPaneModule), reinterpret_cast<LPARAM>(&ci));
//
// NPPM_MSGTOPLUGIN returns FALSE when no plugin with that module name is
// loaded, so the sender knows whether Document Pane is there. Every struct
// starts with its size (version check); only plain C types cross the DLL
// boundary, and strings are valid only during the callback.

#pragma once

#include <cstdint>

namespace dp::interop {

inline constexpr const wchar_t* kDocumentPaneModule = L"DocumentPane.dll";
inline constexpr std::uint32_t kInteropVersion = 1;

enum : long
{
	// info: InteropVersion*. Fills in the version.
	kDpMsgGetVersion = 0x4450'0001,
	// info: DocumentEnumRequest*. Calls onDocument for every open document, in
	// the panel's current order (ignoring the panel's own filter).
	kDpMsgGetDocuments = 0x4450'0002,
	// info: ActivateRequest*. Activates a document like a click in the panel
	// (current view first) and gives the focus to the editor.
	kDpMsgActivate = 0x4450'0003,
};

struct InteropVersion
{
	std::uint32_t structSize = sizeof(InteropVersion);
	std::uint32_t version = 0; // out
};

enum DocumentFlags : std::uint32_t
{
	kDocModified = 1u << 0,
	kDocReadOnly = 1u << 1,
	kDocUntitled = 1u << 2,
	kDocUnavailable = 1u << 3, // deleted on disk or could not be loaded
	kDocActive = 1u << 4,
};

struct DocumentInfo
{
	std::uint32_t structSize = sizeof(DocumentInfo);
	std::uintptr_t bufferId = 0;
	const wchar_t* displayName = nullptr; // with " (2)" when names repeat
	const wchar_t* fileName = nullptr;    // name without folder
	const wchar_t* path = nullptr;        // full path; the name for untitled documents
	const wchar_t* folder = nullptr;      // empty for untitled documents
	std::uint32_t flags = 0;              // DocumentFlags
};

using DocumentCallback = void(__cdecl*)(void* context, const DocumentInfo* doc);

struct DocumentEnumRequest
{
	std::uint32_t structSize = sizeof(DocumentEnumRequest);
	void* context = nullptr;
	DocumentCallback onDocument = nullptr;
	std::uint32_t count = 0; // out: documents reported
};

struct ActivateRequest
{
	std::uint32_t structSize = sizeof(ActivateRequest);
	std::uintptr_t bufferId = 0;
	std::uint32_t done = 0; // out: 1 when the document was found
};

} // namespace dp::interop
