# Document Pane for Notepad++

A dockable **Documents** panel for Notepad++ that lists all open documents and
behaves like the Documents panel of the KDE editor Kate in its *list mode*:
one row per document, live updates, background shading of recently
viewed and edited documents, several sort orders, a regex filter, close buttons,
drag and drop, and Previous/Next Document commands that follow the panel order.

- Notepad++ 8.6.5 or newer, Unicode, x64 (ARM64 and x86 build from the same sources)
- C++20, plain Win32, no MFC/Qt/.NET
- License: GPL-3.0-or-later (see `../LICENSE`)
- Part of the [NppPlugins](../README.md) repository, next to [Command Palette](../CommandPalette/README.md),
  which can switch documents in this panel's order (`/d`).

---

## Features

**Plugins → Document Pane**

| Command | What it does |
|---|---|
| Show Document Pane | Toggles the panel (checked while visible; also a Notepad++ toolbar button). |
| Previous Document / Next Document | Activates the document above/below the active one in the panel's current order, through the visible (filtered) rows, wrapping around. Works while the panel is hidden. |
| Show Active Document | Shows the panel, selects the active document, scrolls to it and focuses the list. |
| Filter Documents | Shows the panel and puts the cursor in its filter field (text selected). Give it a shortcut to start filtering from the editor. |
| Close Untitled Documents | Closes new documents that were never saved: empty ones at once; for the ones with text, one dialog with **Save…**, **Discard** and **Cancel**. |
| Settings… | The settings dialog. |
| About | Version, license and source link. |

There are no default shortcuts; assign them in **Settings → Shortcut Mapper → Plugin commands**.

**The panel** (title *Documents*): a toolbar (New, Open, Save, Save As, Previous,
Next, Show Active Document), a filter field and the list.

- Every open document of both views, once (a document cloned into both views is one row).
- Icon: the Windows icon for the file type; untitled → a plain page. Read-only documents have a
  small lock in the corner of it.
- Unsaved changes: an asterisk before the name and the name in bold. Every row keeps a narrow column
  free for the asterisk, so the names stay aligned and it is visible in a narrow panel too.
- Name: the file name. When several open documents have the same file name, each shows the folder
  that tells it apart, dimmed: `app.xml — server\conf`, `app.xml — client\conf`.
- The panel's title shows how many documents are open (`Documents - 37`), and while filtering how
  many of them are shown (`Documents - 5 of 37`).
- Tooltip: the full path, when the document was last edited, when the file was created, its places
  in the view and edit histories ("Viewed: 4th most recent"; while shading is on), plus "modified by another application" / "deleted on disk" when that applies.
- Files that no longer exist or could not be loaded are drawn with the disabled text colour.
- The active document is always the selected row, in the highlight colour even without focus.
- A single click activates a document and gives the keyboard focus back to the editor.
  Up/Down/PgUp/PgDn/Home/End move the selection; Enter activates. Escape returns to the editor.
- Filtering from the keyboard: **Filter Documents** (assign a shortcut), **Ctrl+F** inside the panel, or just
  start typing while the list has the focus: the typed text goes into the filter field. In the filter field,
  Down moves to the list, Enter activates the selected (or first) row, Escape clears the filter and then
  returns to the editor.
- While the panel has the keyboard focus, keys go to the panel (like other plugin panels), so Notepad++'s
  own shortcuts such as Ctrl+S work again once the focus is back in the editor.
- Optional close button on hover and middle-click to close.
- Multiple selection: Ctrl+click toggles a row, Shift+click (or Shift+arrows) selects a range,
  Ctrl+A selects all visible rows; these don't change the active document. **Delete** or
  **Close N Selected Documents** in the right-click menu closes the selection with one
  combined question for the ones with unsaved changes (Save… / Discard / Cancel). Discard
  reloads saved files from disk and empties untitled ones, so Notepad++ doesn't ask again.
  The same menu has **Save N Selected Documents** (untitled ones get Notepad++'s Save As dialog),
  **Copy Full File Paths** (one per line) and **Move to Other View**. Move to Other View is also
  in the menu of a single document.
- **Select Untitled Documents** in the right-click menu selects all untitled documents that are
  shown, also when they are spread over the list (Tab Order), ready for Delete or the commands above. **Close Untitled Documents**
  below it is the command of the plugin menu: it closes all of them, also the ones a filter hides.
- Right-click menu: Open With ▸, Open…, Copy Full File Path, Rename…, Delete, Reload,
  Open Containing Folder, Move to Other View, Close, Close Other, Print…, Select Untitled Documents,
  Close Untitled Documents, Sort By ▸, Clear History.
- With **Custom Sorting**, rows can be dragged to a new place (insertion marker shown).
  With **Tab Order**, dragging a row moves its tab on Notepad++'s tab bar (within its own view).
  A saved document can be dragged out to Explorer or another program (`CF_HDROP`).
  Files dropped from Explorer onto the list are opened.
- Sort orders: Document Name (default), Document Path, Opening Order, Last Edit, Custom Sorting, Tab Order;
  "Untitled Documents First" (not with Custom Sorting or Tab Order) lists the never-saved
  documents on top, with a separator (as in a menu) between them and the other documents. **Tab Order** lists the
  documents as their tabs are arranged (main view first, then the other view) and follows when
  a tab is moved. **Last Edit** puts the documents you edited in Notepad++ on top, the most recent first
  (the ones with a bar), then other documents with unsaved changes, then the rest by the file's last
  write time. Files that only another program writes (a log) stay below your own edits; new documents
  without text come last. Name and path sorting are
  case-insensitive, locale-aware and use natural number order (`file2` before `file10`).
- The filter matches the file name as a case-insensitive regular expression;
  an invalid expression falls back to a plain substring match. With a forward slash in it,
  the filter matches the full path instead, and `/` stands for either kind of slash:
  `server/` shows everything in a folder named `server`, `conf/app` the `app…` files in `conf`.
- Shading of the 10 most recently viewed and edited documents: the background tint shows how
  recently a document was viewed, the bar at the start of the row how recently it was edited
  (three strengths: the last 3, 4 to 6, 7 to 10).
- Follows Notepad++'s dark mode, per-monitor DPI aware.

## Build

Both plugins build from the repository root, see the [root README](../README.md#build):

- Visual Studio 2022: open `NppPlugins.sln`, pick **Release | x64** (or x86/ARM64), build.
  The DLL is written to `bin\<platform>\Release\DocumentPane\DocumentPane.dll`.
- CMake: `cmake -S . -B build -A x64` and `cmake --build build --config Release` in the root folder.

The unit tests (`DocumentPaneTests`, the UI-free core) are built by CMake and also run on Linux/macOS.
The icons in `res\` and `..\Shared\res\` are generated by `../tools/gen_icons.py` (Python 3 + Pillow);
the generated files are checked in, so the build does not need Python.

## Install

1. Close Notepad++.
2. Create the folder `plugins\DocumentPane` in the Notepad++ installation folder,
   e.g. `C:\Program Files\Notepad++\plugins\DocumentPane\`.
3. Copy `DocumentPane.dll` into it (the 64-bit DLL for 64-bit Notepad++).
4. Start Notepad++ and choose **Plugins → Document Pane → Show Document Pane**.

The panel's dock position and visibility are restored by Notepad++ on the next start.

## Settings

Plugins → Document Pane → Settings… (OK / Cancel / Apply):

| Setting | Default |
|---|---|
| Background shading (on/off) | on |
| Viewed documents' colour | 50 % of the list background mixed with `#9B59B6` |
| Modified documents' colour | `#1A86D0` on a light list, `#3DAEE9` on a dark one |
| Sort by | Document Name |
| Untitled documents first | off (disabled with Custom Sorting and Tab Order) |
| Show toolbar | on |
| Show close button on hovering | off |
| Middle click to close documents | off |

"Default colours" returns both colours to the automatic values, which are
recomputed whenever the list background changes (dark mode, editor theme).

Everything is stored in `DocumentPane.ini` (UTF-8) in Notepad++'s plugin config
folder (`%AppData%\Notepad++\plugins\config\` for a normal installation): the
settings above, the panel visibility, the custom order (by full path; untitled
documents by name), the view/edit histories (so the shading survives a restart) and
when documents with unsaved changes were last edited.
Sort By and Untitled Documents First from the context menu are saved at once.

## Architecture

```
src/core/      UI-free logic, unit-tested (IniFile, StringUtil, colours: ../Shared/common)
  DocumentModel       open documents: buffer ID, path, folder, display name, flags, opening sequence, custom rank
  DocumentSorter      sort orders, untitled first, custom order (pure functions)
  DocumentFilter      regex / substring matching
  DocumentList        the flat sorted+filtered view of the model, Previous/Next navigation
  ShadingHistory      view/edit histories and the shading colours
  NameDisambiguator   "name (2)" for other plugins, the folder hint for same-named files
  Collator            natural, case-insensitive sort keys (LCMapStringEx on Windows)
  Settings            DocumentPane.ini
src/plugin/    Win32 side
  Controller          notifications -> model, panel actions -> Notepad++ commands,
                      requests from other plugins (NPPM_MSGTOPLUGIN, see below)
  DocumentPaneDlg     the docking dialog: toolbar, filter, owner-data list, context menu, drag and drop
  SettingsDlg, CloseUntitledDlg, AboutDlg, ShellUtil, DragDrop
  Strings.h           all UI strings (English)
tests/         doctest unit tests
../Shared/     NppApi (every NPPM_* / Scintilla message), Theme, IconCache, IniFile, the
               Notepad++ API headers and the plugin template's docking helpers
```

### For other plugins

Other plugins can ask Document Pane for the open documents in the panel's order, with their
state, and activate one, through `NPPM_MSGTOPLUGIN` to `DocumentPane.dll`. The messages and
structs are in `../Shared/common/DocumentPaneInterop.h` (`kDpMsgGetVersion`,
`kDpMsgGetDocuments`, `kDpMsgActivate`). Command Palette uses them for `/d`.

A future tree mode can group the same `DocumentModel` by `Document::folder` with a
second view next to `DocumentList`; nothing in the list logic depends on the flat layout.

## Known limitations

- **Pin Document** is not in the context menu: Notepad++ has a pin command
  (`IDM_PINTAB`, 8.7+) but no API to read whether a document is pinned.
- Closing a background document needs Notepad++ to activate it briefly
  (`IDM_FILE_CLOSE` acts on the active document); the previously active document
  is restored right after. The same applies to Rename, Delete and Print from the context menu.
- **Open…** starts in the document's folder only when Notepad++'s *Default directory*
  setting is "Follow current document".
- Notepad++ has no API for the dirty state of a background document. The plugin
  follows `SCN_SAVEPOINT*`, `NPPN_READONLYCHANGED`, `NPPN_FILESAVED` and reads the
  status icon of Notepad++'s own tab (best effort).
- "Modified by another application" is detected by polling file time stamps
  (40 files every 1.5 s; for network paths only the active document). Undoing back
  to the save point after an external change clears the note too early.
- The last edit and creation dates in the tooltip, and the Last Edit order, follow that same
  polling: a change by another program shows up after a moment, on a network path only once the
  document is activated.
- Very long paths (> ~1,000 characters) are shortened at the start in the row tooltip.
  Shell features (Open With, Open Containing Folder, drag out) depend on Explorer's own
  long-path support.
- The About dialog's source link is a placeholder (`Strings.h`, `SourceUrl`).

## Manual test checklist

- [ ] **Session with 200 files**: open a session with 200 files. The list fills once after
      loading (no flicker), in session order with *Opening Order*; sorting, filtering and
      Previous/Next stay instant.
- [ ] **Two views**: clone a document to the other view (one row only). Click it: it activates
      in the current view if there, else in the other one. Close it from the panel: it closes in both views.
- [ ] **Rename / Save As / Delete from the panel**: Rename… updates the name, path, sort position and
      `(2)` counters; Save As of an untitled document moves it out of the "untitled first" group;
      Delete asks, moves the file to the Recycle Bin, closes the row and returns to the previously active document.
- [ ] **External changes**: change an open file in another program: the tooltip shows the
      "modified by another application" line until the document is reloaded or saved. Delete it in Explorer:
      the row is dimmed and the tooltip says "deleted on disk".
- [ ] **Close Other with a modified document and Cancel**: Notepad++ asks for the modified one;
      Cancel stops, the remaining documents stay open, the previous document is active again.
- [ ] **Close Untitled**: empty untitled documents close without a question. With text:
      one dialog; *Save…* runs Save As for each (cancel stops), *Discard* closes them without
      further questions, *Cancel* closes nothing (not even the empty ones). Saved documents are never touched.
      The same from the right-click menu; there it is greyed out without untitled documents.
- [ ] **Dark mode switch** with the panel open: list, toolbar icons, filter field, shading and
      selection colours follow at once.
- [ ] **Unsaved changes**: type in a document: the asterisk appears, the name turns bold and does not
      move; undoing everything or saving removes both. The file-type icon stays. A read-only document
      shows the lock, also together with the asterisk (edit, then set it read-only).
- [ ] **150 % and 200 % DPI** (also moving Notepad++ between monitors with different scaling):
      icons, row height, close button and toolbar scale.
- [ ] **Path longer than 260 characters**: open such a file; name, icon, tooltip, sorting,
      Copy Full File Path and the modified-on-disk check work.
- [ ] Previous/Next with a filter (visible rows only, wrap-around; hidden active document starts at top/bottom).
- [ ] Custom Sorting: drag rows, restart Notepad++, the order is kept. New documents go to the end.
- [ ] Tab Order: the rows are in the order of the tabs. Drag a tab to another place, use Move Tab
      Forward/Backward, open and close documents, move a document to the other view: the list follows.
      Untitled Documents First is greyed out. Drag a row up and down: its tab moves to the same place
      and the active document stays the same. With two views, the insertion marker does not leave
      the rows of the dragged document's view.
- [ ] Last Edit: typing in a document moves it to the top and keeps it in view; undoing
      all changes and saving keep it there; all rows with a bar stand together; a file changed by another
      program stays below them. Clear History sorts by unsaved changes and file times. Type in a new
      document and restart Notepad++: it comes back in the same place. The tooltip's dates match Explorer's.
- [ ] Same file name in different folders: each row shows the folder that tells it apart, dimmed;
      it disappears when only one of them is left open. Sorting and type-ahead still go by the name.
- [ ] Title count: `Documents - N` follows opening and closing; with a filter it reads `n of N`.
- [ ] Path filter: `folder/` shows the documents in that folder, untitled documents are hidden;
      without a slash only the file name is matched.
- [ ] Multiple selection menu: Save N Selected Documents (modified files are saved, an untitled one
      asks for a name, Cancel stops), Copy Full File Paths (paste: one path per line), Move to Other View.
      The active document is the same afterwards.
- [ ] Select Untitled Documents: in Tab Order with saved and untitled documents mixed, the command
      selects exactly the untitled rows and the active document stays active; Delete closes them. It is
      greyed out when no untitled document is shown.
- [ ] Move to Other View with empty new documents: with one view, create five new documents, select
      `new 3` and `new 4`, Move to Other View: both are in the other view, none is closed and none
      is marked modified. Also from the menu of a single row.
- [ ] Untitled Documents First: a separator row (like a menu separator) stands between the untitled
      documents and the others. It is not there when there are only untitled or only saved documents
      (also after filtering). It cannot be clicked or selected; Up/Down and Page Up/Down skip it;
      Shift+click and Ctrl+A across it select only documents.
- [ ] Shading: view and edit several documents; Clear History removes all tints and bars; Replace All in
      a document counts as an edit. The bar stays visible on the selected row.
- [ ] Middle click and hover close button (both off by default).
- [ ] Keyboard filtering: Filter Documents shortcut from the editor, Ctrl+F in the list, typing in the list,
      Backspace in the list, Escape twice from the filter field.
- [ ] Multiple selection: Ctrl/Shift+click, Ctrl+A, Delete. With modified and untitled documents in the
      selection: one dialog; Save… saves (Save As for untitled), Discard closes without further questions,
      Cancel closes nothing. A plain click ends the multiple selection.
- [ ] Panel visibility and dock position survive a restart.
- [ ] Scroll bar going away: create more documents than the list can show (the list scrolls to
      the last one), select most of them in the panel and close them in one go so that the rest
      fits again: the remaining rows start at the top, with no blank space, and stay drawn without
      hovering. Click the toolbar's New button: the new row appears at once.

## Deviations from the specification

See [DEVIATIONS.md](DEVIATIONS.md).

## Third-party code

- Notepad++ plugin API headers and the plugin template's docking helpers (`../Shared/npp/`), GPL-3.0-or-later, © Don Ho and contributors.
- [doctest](https://github.com/doctest/doctest) (`../Shared/third_party/doctest.h`), MIT license.
