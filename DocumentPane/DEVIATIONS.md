# Deviations and API findings

Where the specification and the real Notepad++ API (headers and sources of the
current Notepad++ master, checked against 8.6.5) differ, the plugin follows the
real API. Every such case is listed here.

## Notepad++ API details that differ from the specification

1. **Untitled documents.** `NPPM_GETFULLPATHFROMBUFFERID` does return only the
   name ("new 1") for a buffer without a file. That is the test used: a path
   without `\` or `/` is untitled. A file name can never be a bare name in
   Notepad++, so this is reliable and needs no extra message.

2. **New documents are not announced with `NPPN_FILEOPENED`.** File → New and the
   "new 1" document that Notepad++ creates when the last tab is closed only arrive
   as `NPPN_BUFFERACTIVATED`. The plugin adds an unknown buffer when it is activated,
   and a 0 ms reconcile pass after open/close notifications catches anything else.

3. **No API for the dirty state of a background document.** `NPPN_READONLYCHANGED`
   carries `DOCSTATUS_BUFFERDIRTY`, but only when the read-only state changes.
   `SCN_SAVEPOINTLEFT/REACHED` cover edits in the visible documents. For the
   initial state (session restore, snapshot files) and for documents Notepad++
   keeps dirty after a save point is reached (unsynced or snapshot-restored
   documents), the plugin reads the status icon of Notepad++'s own tab
   (`TCM_GETITEM`, image index: saved/unsaved/read-only/monitoring). This is a
   best-effort read of Notepad++'s UI and is the least robust part of the plugin.

4. **Plugins are notified before Notepad++ handles a Scintilla notification.**
   Notepad++ forwards `SCN_*` to plugins first and then updates its own state, so
   the plugin re-reads the final state in a posted message afterwards.

5. **`NPPN_GLOBALMODIFIED`** carries the buffer ID in `nmhdr.hwndFrom` (not
   `idFrom`), and Notepad++ 8.6.5+ no longer sends `SCN_MODIFIED` for Replace All.
   Both are handled as the headers describe.

6. **Panel close button (`DMN_CLOSE`).** The docking manager reads
   `DWLP_MSGRESULT`; a stale non-zero value from an earlier message stops the panel
   from closing. The plugin sets it to 0 and updates the menu check itself.

7. **Pin Document is left out.** Notepad++ 8.7+ has `IDM_PINTAB`, but no message or
   notification tells a plugin whether a document is pinned, so a correct
   "Pin"/"Unpin" label is impossible (the specification allows leaving it out).

8. **Close Untitled → Discard.** Closing a modified untitled document through
   `IDM_FILE_CLOSE` always makes Notepad++ ask. To discard without further questions,
   the plugin empties the document (`SCI_CLEARALL`, `SCI_SETSAVEPOINT`) first;
   Notepad++ closes an empty untitled document silently. Setting only the save
   point is not enough for documents restored from a session snapshot.

9. **Lengths of background documents.** There is no API for them, so Close Untitled
   activates each untitled document briefly to read `SCI_GETLENGTH`, then restores
   the previously active document. The same "activate, act, restore" pattern is used
   for Close, Rename, Delete and Print on a background document, as the
   specification asks (they all act on the active document).

10. **Open… in the document's folder.** `IDM_FILE_OPEN` has no folder parameter;
    it starts in the active document's folder only with Notepad++'s *Default
    directory = Follow current document*. The plugin activates the document first.

11. **Hidden view placeholder.** When only one view is shown, the hidden view
    still holds an empty "new N" document that Notepad++ shows nowhere, and
    `NPPM_GETNBOPENFILES` / `NPPM_GETBUFFERIDFROMPOS` still report it. The plugin
    skips a view for which `NPPM_GETCURRENTDOCINDEX` returns -1 (hidden), and
    re-checks when the visible views change. (Found in testing: it showed up as
    a second "new 1" row.)

12. **Moving empty new documents to the other view.** When a document arrives in a view
    whose only document is untitled and has no unsaved changes, Notepad++ closes that
    one (`Notepad_plus::loadBufferIntoView`; meant for the empty "new 1" of a fresh
    view). With Move to Other View on several empty new documents, the first one moved
    was closed when the second followed. The plugin keeps a document that is shown in the
    other view (a hidden view's placeholder is still replaced) by inserting one character
    into it for the duration (which makes it "modified") and undoing that at the end;
    the undo history is emptied again when it was empty before. These changes do not
    count as edits for the shading. (Found in testing.)

## Other decisions

- **Sort keys** use `LCMapStringEx(LOCALE_NAME_USER_DEFAULT, LCMAP_SORTKEY |
  LINGUISTIC_IGNORECASE | SORT_DIGITSASNUMBERS)` and are cached per document, so
  sorting 2,000 documents is a `memcmp` per comparison. The unit tests use a
  portable natural, case-insensitive collator with the same contract.
- **"Modified by another application"** is found by polling file times (40 files
  every 1.5 s, network paths only while active), because Notepad++ only reports it
  when the document is activated.
- **Disk state for paths longer than 260 characters** is read through `\\?\` paths.
- **Drag and drop** uses OLE (`DoDragDrop`) for both reordering and dragging out,
  so a row can be dropped on Explorer (`CF_HDROP`, copy/link) and files from Explorer
  can be dropped on the list to open them.
- **Shading style.** The specification asked for Kate's formula, which mixes "viewed" and
  "edited" into one colour. That is hard to read back, so the two are shown apart (a tint and
  a bar) and Kate's formula was removed. A `Style` entry in an older `DocumentPane.ini` is ignored.
- **Last edit of unsaved changes.** Notepad++ has no API for when a document was changed, so the
  plugin records the time of text changes itself and keeps it in `DocumentPane.ini` for documents
  that come back with unsaved changes. Changes made before this version have no time.
  *Last Edit* therefore goes by the edit history first, the same one that draws the bars.
- **Shading colours** are only computed when the setting is on; the "auto" tint is
  50 % list background + `#9B59B6`, recomputed on theme/dark-mode changes; the bar has full
  colours of its own. Explicit colours chosen in Settings are kept.
- **Icons** were drawn for this plugin (`tools/gen_icons.py`); no icons from Kate or
  KDE are used.

## Not verified here

The code was built in a Linux container: the core and its 38 unit tests
(167 assertions) build and pass with GCC, and the whole plugin DLL compiles and
links with MinGW-w64 (x64) without warnings in the plugin's own code. It has
**not** been compiled with MSVC 2022 yet, and it has **not** been run inside
Notepad++. The manual test checklist in the README covers what still needs a
real Notepad++.
