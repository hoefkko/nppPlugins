# Document Pane: specification

What the plugin does and why. The original, longer brief is
`../npp-document-pane-plugin-prompt.md`; where the real Notepad++ API forced a
different choice, `DEVIATIONS.md` explains it. User-facing details are in `README.md`.
When this file and the code disagree, fix one of them on purpose; don't let them drift.

## Purpose

Notepad++'s tab bar stops being useful past a few dozen files. Document Pane is a
dockable **Documents** panel, modelled on Kate's Documents panel in *list mode*, that
lists every open document in one place, shows where you have been working, and lets
you move between documents in an order you choose. Tree mode (grouping by folder) is
out of scope for now, but the model keeps each document's folder so it can be added.

## Scope

- Notepad++ 8.6.5+, Unicode, x64 (x86 and ARM64 from the same sources).
- One DLL: `plugins\DocumentPane\DocumentPane.dll`. Works without the other plugins.
- English only; all UI strings in `src/plugin/Strings.h`.

## Behaviour

### The list
- Every open document of both views, **one row per buffer** (a clone in both views is one row).
- Live updates from Notepad++ notifications, no full rebuild and no flicker. Session
  loads are batched (collect, then apply on a 0 ms timer). Must stay instant with 2,000
  documents: owner-data ListView, cached sort keys.
- Row: state icon (modified > read-only > shell file-type icon; untitled = plain page),
  file name, and for a file name that several open documents share the folder that tells
  them apart, dimmed: `app.xml — server\conf` (the shortest end of the path that no other
  document of that name has; gone when the name is no longer shared). Kate's `name (2)`
  counter is not shown any more; it is still the display name that sorting uses and that
  other plugins get. Tooltip with full path plus "modified by another application" /
  "deleted on disk". Missing or unloadable files are drawn dimmed.
- **The active document is always the selected row**, highlighted even without focus.
  A click activates and returns focus to the editor; the panel only keeps focus via
  Show Active Document, Filter Documents, or a click in the filter field.
- Multiple selection (Ctrl/Shift+click, Ctrl+A) for closing several documents with one
  combined Save / Discard / Cancel question, and for Save, Copy Full Path Names (one
  per line) and Move to Other View. It never changes the active document.
- The panel's title shows the number of documents (`Documents - 37`), or how many of them
  the filter shows (`Documents - 5 of 37`).

### Recently used shading (Kate's formula)
- Two histories, most recent first, max **10** each: **viewed** (activated) and
  **edited** (text changed, throttled to once per document per 500 ms; Replace All counts).
- Viewed documents are tinted **purple** (`#9B59B6`), edited ones get **blue**
  (`#3DAEE9`) mixed in, strongest for the most recent. Defaults are 50 % of the actual
  list background mixed with those colours, recomputed on theme/dark-mode changes.
- The exact formula is in `ShadingHistory` and its tests; it must keep matching Kate.
- Both histories are **persisted** (by path) so the shading survives a restart.
  Clear History empties them.

### Sorting and filtering
- Sort orders: Document Name (default), Document Path, Opening Order, Custom Sorting, Tab Order.
  Name and path compare case-insensitively, locale-aware, natural numbers (`file2` < `file10`).
- *Untitled Documents First* puts never-saved documents on top; disabled with Custom Sorting
  and Tab Order. A separator like a menu's (an empty row with a line across its middle)
  stands between the untitled documents and the others. It is shown only when both groups
  have visible rows, cannot be selected, clicked or hovered, and the keyboard skips it.
- Custom Sorting: drag rows to reorder (insertion marker); new documents go to the end;
  order is saved by full path (untitled by name).
- Tab Order: the order of the tabs on Notepad++'s tab bars, main view first, then the other
  view (a document cloned to both views is listed at its first tab). Moving a tab moves its
  row (`NPPN_DOCORDERCHANGED`, then the positions are read again). Dragging a row moves
  its tab: Notepad++ has no "move tab to index", so the tab is activated, moved one place
  at a time with Move Tab Forward/Backward, and the previous document is activated again.
  A row stays within the rows of its own view (a tab cannot change tab bars this way).
- Filter: case-insensitive regex on the file name, substring fallback when the
  regex is invalid, no error shown. Never changes the active document.
  With a forward slash in the text the full path is matched instead, each slash standing
  for either path separator (`server/conf/`). The backslash cannot be that sign: it is the
  regex escape character.
- Previous/Next Document follow the panel's visible order, wrap around, and work
  while the panel is hidden.

### Closing and commands
- Always close **through Notepad++** (`IDM_FILE_CLOSE` on the activated document) so its
  save prompt, Restore Recent Closed File and session/backup handling stay intact; then
  restore the previously active document.
- Commands that only act on the active document (Close, Rename, Delete, Print, Open…)
  use "activate, act, restore".
- Close Other closes one by one and stops when the user cancels a Notepad++ prompt.
- Close Untitled Documents: empty ones close silently; for ones with text, one dialog
  (Save… / Discard / Cancel). Discard empties the buffer first so Notepad++ doesn't ask again.
- Context menu: Open With ▸, Open…, Copy Location, Rename…, Delete, Reload, Open
  Containing Folder, Close, Close Other, Print…, Sort By ▸, Clear History. On a multiple
  selection: Close / Save N Selected Documents, Copy Full Path Names, Move to Other View.
  Move to Other View is also there for a single document. Select Untitled Documents
  (always in the menu) selects every untitled row that is shown, in any sort order. Empty new documents moved
  together all arrive (see `DEVIATIONS.md`, 12). Pin Document
  is left out (no API to read the pinned state).
- Drag a saved document out as `CF_HDROP`; files dropped from Explorer are opened.

### Settings
`DocumentPane.ini` (UTF-8) in the plugin config folder: shading on/off and colours,
sort order, untitled first, toolbar, hover close button (off), middle-click close (off),
panel visibility, custom order, view/edit histories. Context-menu changes save at once.

### For other plugins
`NPPM_MSGTOPLUGIN` interface in `../Shared/common/DocumentPaneInterop.h`: get version,
get documents in panel order with state, activate. Command Palette's `/d` uses it.
Keep it backward compatible; bump `kInteropVersion` only for breaking changes.

## Design

- `src/core/` is UI-free and unit-tested: `DocumentModel`, `DocumentSorter`,
  `DocumentFilter`, `DocumentList` (flat view + Previous/Next), `ShadingHistory`,
  `NameDisambiguator`, `Collator`, `Settings`.
- `src/plugin/` is Win32: `Controller` (notifications to model, actions to Notepad++),
  `DocumentPaneDlg` (the panel), the dialogs, `ShellUtil`, `DragDrop`.
- Every `NPPM_*` / Scintilla message goes through `../Shared/common/NppApi`.

## Known weak spots

- Dirty state of background documents has no API; it is partly read from Notepad++'s
  tab icons (best effort, the least robust part).
- "Modified by another application" is polled (40 files every 1.5 s).
