# Prompt: build a "Document Pane" plugin for Notepad++

You are an experienced Windows C++ developer who knows the Notepad++ plugin API well. Build a Notepad++ plugin named **Document Pane**. It adds a dockable panel that lists all open documents and behaves like the **Documents** panel of the KDE text editor Kate, in Kate's **list mode**. Kate's **tree mode** (documents grouped by folder) is out of scope for this version. Design the code so that a tree mode can be added later without rewriting the list logic (see "Architecture").

Everything below is required unless it is marked **(optional)**. When a Notepad++ API detail in this prompt turns out to be wrong for the current Notepad++ version, follow the real API and say so in your summary. Never guess silently.

---

## 1. Target and technology

- **Notepad++:** 8.6.5 or newer, 64-bit (x64). Also build ARM64 and x86 if it costs nothing extra.
- **Language and toolkit:** C++20, plain Win32 API, no MFC, no Qt, no .NET. Build with Visual Studio 2022 (MSVC v143) or newer, with a `.sln`/`.vcxproj` **and** a `CMakeLists.txt`.
- **Starting point:** the official Notepad++ plugin template (https://github.com/npp-plugins/plugintemplate) and the docking dialog helpers it ships (`DockingDlgInterface`, `StaticDialog`).
- **Plugin API reference:** `PowerEditor/src/MISC/PluginsManager/Notepad_plus_msgs.h` and `menuCmdID.h` from the Notepad++ repository. Use the current versions of these headers.
- **Output:** `DocumentPane.dll`, installed as `plugins\DocumentPane\DocumentPane.dll`.
- **Unicode** throughout (`wchar_t`, `-W` APIs). Long paths (> MAX_PATH) must work.
- **Per-monitor DPI aware:** icon sizes, row heights and the close button scale with the monitor DPI.
- **Dark mode:**
  - follow Notepad++'s dark mode (`NPPM_ISDARKMODEENABLED`, `NPPM_GETDARKMODECOLORS`, `NPPN_DARKMODECHANGED`);
  - theme the panel's child controls with `NPPM_DARKMODESUBCLASSANDTHEME`;
  - provide light **and** dark toolbar icons (`NPPM_ADDTOOLBARICON_FORDARKMODE`).

## 2. Plugin menu and commands

In **Plugins → Document Pane**:

| Command | Behaviour |
|---|---|
| Show Document Pane | Toggles the panel. Checked while it is visible (`NPPM_SETMENUITEMCHECK`). Also on the Notepad++ toolbar. |
| Previous Document | Activates the document **above** the active one in the panel's current order. Wraps from the first to the last. Works while the panel is hidden. |
| Next Document | Same, **below**, wrapping from the last to the first. |
| Show Active Document | Shows the panel, selects the active document, scrolls it into view and gives the panel the keyboard focus. |
| Close Untitled Documents | Closes all **new documents that were never saved**. Empty ones close at once. For the ones with text, the user is asked to save, discard or cancel (see §8). |
| Settings… | Opens the settings dialog (§10). |
| About | Version, license, link to the source. |

- **Shortcuts:** no default shortcuts. The user assigns them in Notepad++'s Shortcut Mapper. Kate uses Alt+Up/Alt+Down for Previous/Next Document, but in Notepad++ those keys belong to the function call tips.
- **Visibility:** the panel's visibility and dock position are remembered across restarts. Notepad++ does this for docking dialogs when registered correctly with `NPPM_DMMREGASDCKDLG`; also store "visible" in the plugin config and re-show on `NPPN_READY`.

## 3. Panel layout

Top to bottom:

1. **Toolbar** (can be hidden, §10), small icons only, in this order:
   - New (`IDM_FILE_NEW`), Open (`IDM_FILE_OPEN`)
   - separator
   - Save (`IDM_FILE_SAVE`, saves the *active* document), Save As (`IDM_FILE_SAVEAS`)
   - separator
   - Previous Document, Next Document, Show Active Document

   Each button has a tooltip. Icons follow light/dark mode.
2. **Filter field** with placeholder text `Filter…` and a clear button (§7).
3. **The document list** (§4), filling the rest of the panel.

Panel title: **Documents**.

## 4. The document list

### 4.1 Which documents
- **Every open document**, in both Notepad++ views (main and sub view).
- **One row per document.** A document that is open in both views (same buffer ID) appears **once**.
- **Live updates.** The list follows these events without a full rebuild (no flicker, keep the scroll position and selection):
  - `NPPN_FILEOPENED`, `NPPN_FILECLOSED`, `NPPN_FILERENAMED`, `NPPN_FILESAVED` (save-as changes the name and path);
  - `NPPN_FILEDELETED`, `NPPN_BUFFERACTIVATED`, `NPPN_DOCORDERCHANGED`, `NPPN_SNAPSHOTDIRTYFILELOADED`;
  - `NPPN_READONLYCHANGED` (its `docStatus` carries `DOCSTATUS_BUFFERDIRTY` and `DOCSTATUS_READONLY`);
  - `SCN_SAVEPOINTLEFT` / `SCN_SAVEPOINTREACHED` for the modified state;
  - `NPPN_GLOBALMODIFIED` (Replace All).
- **Session load:** when many documents are opened at once, for example at startup, coalesce the updates. Collect the new buffer IDs and apply them in one batch after a 0 ms timer, as Kate does. Build the initial list on `NPPN_READY`.
- **Scale:** with 2,000 open documents, opening, closing, sorting and filtering must stay instant. Use a virtual (owner-data) ListView or an equivalent owner-drawn control.

### 4.2 What a row shows
- **Icon:**
  1. **modified** (unsaved changes) → a "modified" icon (the same idea as the red/blue save icons on Notepad++ tabs);
  2. **else read-only** → a lock icon;
  3. **else** the Windows file-type icon for the file's extension (`SHGetFileInfo` with `SHGFI_USEFILEATTRIBUTES`, cached per extension);
  4. **untitled** documents → a plain text-document icon.
- **Name:**
  - the file name without folder, e.g. `server.log`;
  - untitled documents show their Notepad++ name, e.g. `new 1`;
  - when two or more open documents have the **same file name** in different folders, append a counter to all but the first opened, like Kate: `server.log`, `server.log (2)`, `server.log (3)`. When the duplicates are reduced to one, the counter disappears.
- **Tooltip:**
  - the full path; untitled documents show their name;
  - when the file was **modified by another program** or **deleted on disk**, add a second line: "The document has been modified by another application." / "The document has been deleted on disk.";
  - remove that line once the document is reloaded or saved.
- **Dimmed text:** use the theme's disabled text colour for documents whose file **no longer exists** or **could not be loaded**.
- **Background shading** (§6).
- **Close button** on hover (§5), when enabled.

### 4.3 Keeping the active document selected
- The **active document is always the selected row**. When the active buffer changes (`NPPN_BUFFERACTIVATED`), select its row and scroll it into view.
- The selection keeps its **active highlight colour** even when the panel does not have the focus.
- After clicking a row, the **keyboard focus goes back to the editor**, so the user can type at once. The panel takes the focus only through "Show Active Document" or when the user clicks the filter field.

## 5. Mouse and keyboard

- **Single left click** on a row activates that document; no double-click needed. Use `NPPM_ACTIVATEDOC(view, index)`.
  - If the document is in the **current view**, activate it there; else in the other view. Get the position with `NPPM_GETPOSFROMBUFFERID(bufferID, currentView)`.
- **Enter** on the selected row activates it. **Up/Down/PgUp/PgDn/Home/End** move the selection; this only activates the document on Enter or click.
- **Close button on hover** (setting, default **off**): a small × at the right end of the row under the mouse. Clicking it closes that document (§8) without activating it first, unless closing requires activation.
- **Middle click closes** (setting, default **off**): middle-clicking a row closes that document.
- **Right click** opens the context menu (§9). It first selects the clicked row, and restores the previous selection after the menu closes.
- **Drag and drop:**
  - with **Custom Sorting** (§7), rows can be dragged up and down to reorder them, with a visible insertion marker;
  - with any other sort order, rows cannot be reordered;
  - **(optional)** dragging a row **out** of the panel, for example to Explorer or another program, offers the file (`CF_HDROP`). Never for untitled documents.

## 6. Background shading of recently used documents

Kate tints the background of recently **viewed** and recently **edited** documents. The most recent ones get the strongest tint, so you can see where you have been working. Implement it exactly like this:

- Keep two histories of document IDs, **most recent first**, each at most **10** entries:
  - **view history:** a document moves to the front when it becomes the active document;
  - **edit history:** a document moves to the front when its text is changed (`SCN_MODIFIED` with insert/delete flags, `NPPN_GLOBALMODIFIED`). Throttle this: at most one history update per document per 500 ms.
  - A closed document is removed from both histories.
- For every document in at least one history, with `hc` = size of the view history, `ec` = size of the edit history, `viewRank` = 1-based position in the view history (0 if absent), `editRank` = 1-based position in the edit history (0 if absent):

  ```
  shade = viewShade
  if editRank > 0:
      v = hc - viewRank
      e = (ec - editRank + 1)^2
      n = max(v + e, 1)
      shade = (viewShade * v + editShade * e) / n          // per RGB channel, integer math
  t = clamp((hc - viewRank + 1) / hc, 0, 1)               // hc > 0; if hc == 0 use t = 1
  background = mix(listBackground, shade, t)               // linear per channel: base + (shade - base) * t
  ```
- Documents in neither history keep the normal background.
- **Clear History** (context menu, §9) empties both histories and removes all tints.
- **Settings:** shading on/off and the two colours (§10). When the light/dark mode changes, recompute the backgrounds.
- **Default colours:** 50 % of the list background mixed with
  - **viewed:** `#9B59B6` (purple), which gives about `#CDACDA` on white and `#5F3F6F` on a dark background;
  - **edited:** `#3DAEE9` (blue), which gives about `#9ED6F4` on white and `#307391` on dark.

  Compute them from the actual background rather than hard-coding the mixed values.
- The selection highlight is drawn on top of the shading.

## 7. Sorting and filtering

### 7.1 Sort orders (exactly one is active)
| Sort order | Meaning |
|---|---|
| **Document Name** (default) | By the displayed name. Case-insensitive, locale-aware, with **natural number order** (`file2` before `file10`): `CompareStringEx` with `LINGUISTIC_IGNORECASE \| SORT_DIGITSASNUMBERS`. |
| **Document Path** | By full path, compared the same way. Untitled documents compare by their name. |
| **Opening Order** | The order in which the documents were opened in this Notepad++ session. Documents restored from the session keep the session's order. |
| **Custom Sorting** | The user's own order, changed by dragging rows (§5). New documents are added at the end. The order is saved across restarts, keyed by full path; untitled documents by name. |

### 7.2 "Untitled Documents First" (checkbox, default off)
- When checked, **new documents that were never saved** are shown at the **top**, before all others.
- **Within** each group (untitled / saved) the chosen sort order applies.
- **Disabled (greyed out) with Custom Sorting**, because there the user decides the order.
- When an untitled document is saved under a file name, it immediately moves to its normal place. Renames and save-as re-sort live.
- **Untitled** = a buffer with no file on disk. `NPPM_GETFULLPATHFROMBUFFERID` returns only the name (no folder) for such buffers; verify this and use the most reliable test.

### 7.3 Filter
- The filter field filters the list **as you type**. It matches the **displayed name** as a **case-insensitive regular expression** (`std::wregex` with `icase`).
- If the text is not a valid regular expression, fall back to a case-insensitive **substring** match. Don't show an error.
- An empty filter shows everything. The clear button empties the filter.
- Filtering never changes the active document. If the active document is filtered out, nothing is selected until it becomes visible again.
- Previous/Next Document (§2) move through the **visible** rows only. If the active document is hidden, start from the top/bottom.

## 8. Closing documents

- Always close through Notepad++ itself, so its own behaviour stays intact: activate the document if needed, then `NPPM_MENUCOMMAND` with `IDM_FILE_CLOSE`. That keeps:
  - the "save changes?" question for modified documents;
  - "Restore Recent Closed File" (Ctrl+Shift+T);
  - the session and backup handling.
- After closing a document from the panel, restore the previously active document if it is still open. The user should not end up somewhere else.
- **Close Other** closes all open documents except the one the context menu was opened on, one by one through Notepad++, so each modified one gets Notepad++'s own save question. Stop if the user cancels one of those questions. Like Kate's panel, don't ask an extra confirmation first.
- **Close Untitled Documents** (§2) closes all untitled documents:
  - **empty** ones are closed without a question;
  - if any has **text**, first show **one** dialog listing those documents, with **Save…** (Notepad++'s save-as for each, in turn), **Discard** (close without saving) and **Cancel** (close nothing);
  - saved documents are never touched;
  - if no untitled document is open, do nothing.

  Because Notepad++ itself asks per document when a modified buffer is closed, implement **Discard** so that Notepad++ does not ask again for each one. For example, mark the buffer unmodified first (Scintilla `SCI_SETSAVEPOINT` on that buffer), or use a Notepad++ API intended for this. Explain your choice.

## 9. Context menu

**On a saved document:**
1. **Open With** ▸ the Windows "Open with" choices for the file (`SHAssocEnumHandlers` for the submenu, plus "Choose another app…" with `SHOpenWithDialog`).
2. **Open…** — Notepad++'s open dialog, starting in the document's folder.
3. separator
4. **Copy Location** — copies the full path to the clipboard.
5. **Rename…** — `IDM_FILE_RENAME` on that document.
6. **Delete** — `IDM_FILE_DELETE` on that document. Notepad++ asks for confirmation and moves the file to the Recycle Bin.
7. **Reload** — reloads the document from disk (`NPPM_RELOADBUFFERID` or `IDM_FILE_RELOAD`).
8. **Pin Document** / **Unpin Document** — through Notepad++'s own pin-tab command, if this Notepad++ version has one and its state can be read. Otherwise leave it out and say so in your summary.
9. separator
10. **Open Containing Folder** — Explorer with the file selected (`SHOpenFolderAndSelectItems`).
11. separator
12. **Close**, **Close Other** (§8)
13. separator
14. **Print…** — `IDM_FILE_PRINT` on that document.

**On an untitled document:** only **Close**, then a separator.

**Always**, at the end:
- **Sort By** ▸ Document Name · Document Path · Opening Order · Custom Sorting (radio items), separator, **Untitled Documents First** (checkbox, disabled with Custom Sorting).
- **Clear History** — only shown when shading is enabled.

**On empty space** (no row): only the "always" part.

Commands that act on "that document" act on the row that was right-clicked, not on the active document. When a Notepad++ menu command only works on the active document, activate the right-clicked document first. Afterwards, return to the previously active document unless the command naturally changes it (Close, Rename).

## 10. Settings dialog and storage

**Settings dialog** (Plugins → Document Pane → Settings…), with OK, Cancel and Apply:

| Setting | Control | Default |
|---|---|---|
| Background shading | group box with checkbox | on |
| Viewed documents' shade | colour button | §6 |
| Modified documents' shade | colour button | §6 |
| Sort by | combo: Opening Order, Document Name, Document Path, Custom Sorting | Document Name |
| Untitled documents first | checkbox (disabled while Sort by = Custom Sorting) | off |
| Show toolbar | checkbox | on |
| Show close button on hovering | checkbox | off |
| Middle click to close documents | checkbox | off |

**Storage:**
- Store the settings in an INI or XML file in the folder from `NPPM_GETPLUGINSCONFIGDIR`, e.g. `DocumentPane.ini`.
- Changes made in the context menu (Sort By, Untitled Documents First) are applied at once and also saved.
- Also store:
  - the panel visibility;
  - the custom order (§7.1);
  - **(optional)** the view and edit histories, by path, so the shading survives a restart.

**Localisation:** keep all UI strings in one place (one header or resource table), English only for now.

## 11. Architecture

Keep the logic separate from the Win32 UI, so that it can be unit-tested and a tree mode can be added later.

- **`DocumentModel`:**
  - the list of open documents: buffer ID, path, display name, untitled flag, modified/read-only/deleted/changed-on-disk flags, opening sequence number;
  - updated from Notepad++ notifications;
  - no Win32 UI code.
- **`DocumentSorter`:** the sort orders, "untitled first", custom order. Pure functions over the model.
- **`DocumentFilter`:** regex/substring matching.
- **`ShadingHistory`:** the view/edit histories and the colour formula from §6.
- **`NameDisambiguator`:** the `name (2)` logic.
- **`DocumentPaneDlg`:** the docking dialog, list control, toolbar, filter field and context menu. It only reads from the model and sends commands to Notepad++.
- **`Settings`:** load/save.
- **`NppApi`:** a thin wrapper around all `SendMessage(nppHandle, NPPM_…)` calls, so they are in one place.

The list control shows a flat, sorted, filtered view of the model. A future tree mode would group the same model by folder, so the model must already store the full path and folder of each document.

## 12. Tests and deliverables

**Unit tests** (any small framework, e.g. doctest or GoogleTest, built by CMake) for:
- every sort order;
- "untitled first" combined with each sort order, and an untitled document that gets saved;
- natural number sorting;
- case-insensitive regex filter and the substring fallback;
- the shading formula, with hand-calculated values for: only viewed, viewed and edited, edited but not viewed (clamp), and empty histories;
- the `name (2)` disambiguation when documents open and close;
- Previous/Next order with wrap-around and with a filter.

**Manual test checklist** in the README, at least covering:
- opening a session with 200 files;
- two views with the same document in both;
- renaming, save-as and deleting a file from the panel;
- a file changed and deleted by another program;
- Close Other with a modified document and Cancel;
- Close Untitled with empty and non-empty documents and each of Save/Discard/Cancel;
- dark mode switch while the panel is open;
- 150 % and 200 % DPI;
- a path longer than 260 characters.

**Deliverables:**
- full source with build files;
- `README.md` (features, build, install, settings, known limitations);
- `LICENSE` (GPL-3.0-or-later, compatible with Notepad++);
- a short summary of any place where you had to deviate from this prompt and why.

## 13. Out of scope for this version

- Tree mode (documents grouped by folder), "Show full path" for folders, expand/collapse.
- Kate's "Open Widgets" group, Git history, external tools.
- Translations other than English.
