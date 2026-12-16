# Command Palette: specification

What the plugin does and why. User-facing details are in `README.md`.
When this file and the code disagree, fix one of them on purpose; don't let them drift.

## Purpose

One search box for everything in Notepad++, like VS Code's command palette or
JetBrains' *Find Action*: find any menu command (plugins included) by typing a few
letters, and reach documents, lines, files, languages, sessions, bookmarks, text
search and text transforms through short prefixes, without the mouse.

## Scope

- Notepad++ 8.6.5+, Unicode, x64 (x86 and ARM64 from the same sources).
- One DLL: `plugins\CommandPalette\CommandPalette.dll`. Works alone; with Document Pane
  installed, `/d` uses the panel's order, names and states (via
  `../Shared/common/DocumentPaneInterop.h`).
- A light popup centred over Notepad++. Escape or a click elsewhere closes it.
- Menu entries: Command Palette, Go to Document, Go to Line, Search in Document, Open
  File, Transform Text, About. No default shortcuts.
- English only; all UI strings in `src/plugin/Strings.h`.

## Modes

| Prefix | Lists | Enter |
|---|---|---|
| *(none)* | enabled menu-bar commands with menu path, shortcut, check mark | runs it (`WM_COMMAND`) |
| `/d` | open documents | activates |
| `:42`, `:42:10` | the target line | goes there |
| `/f` | files/folders of the document's folder or a typed path; Tab completes | opens / enters folder |
| `/t` | text transforms | applies |
| `/l` | Language menu entries, UDLs included | sets the language |
| `/s` | known session files, load/save entries | loads/saves |
| `/b` | bookmarked lines | jumps |
| `/g` | lines containing the text (max 1,000) | jumps and selects |
| `/r` | recent files | reopens |
| `/?` | all prefixes | puts the prefix in the box |

## Matching and ranking

Every typed word must match (any order). Name matches count more than menu-path/folder
matches. Fuzzy matching is **in order**: the letters must appear in sequence, starting
at a word start (upper case letters, digits and characters after `.` `_` `-` space start words).

Ranking, best first:
1. the name **starts with** the typed text;
2. the typed letters are the **word initials** (`of` → *Open File*), consecutive words before skipped ones;
3. a **whole word** (*Show End **of** Line*);
4. the start of a word;
5. letters partly at word starts (graded fuzzy);
6. a piece **inside a word** (*C**of**feeScript*);
7. a match in the menu path only.

- **Shorter name** breaks ties.
- **Recently used** commands get a small nudge, only from **2 typed letters** on (one
  letter matches so much that the shortest names should win). The nudge only reorders
  matches of similar quality; it must never lift an item above a clearly better match
  kind. With an empty box, recently used commands are listed first.
- Matched characters are drawn bold in the accent colour.
- Open documents (`/d`) keep their file-type icon, with a lock in its corner when read-only, and
  have an asterisk before the name with unsaved changes. The name is not bold as in Document
  Pane: bold means "matched" here.

## Which commands are listed

- Disabled (greyed) menu commands are left out.
- *Edit › On Selection* items and *Redact Selection* are hidden **without a selection**
  (Notepad++ keeps them enabled anyway).
- *Encoding › Character sets* (~50 code pages), recent-file entries and the Window
  menu's document list are left out (`/r` and `/d` cover the latter two).
- All exclusions are by **command ID ranges, never menu text**, so they work in every
  Notepad++ UI language.

## Scope chips

- A prefix turns into a chip **as soon as it is typed** (`/d`, `:` …), no space needed;
  a space right after it is ignored. Pasting `/l json` gives a chip plus `json`.
- **Backspace on an empty chip** removes it and leaves `/` with the prefix list.
  Backspace after a chip with text keeps the text.
- Escape removes chip and text; the next Escape closes. The chip's × removes it and keeps the text.

## `/g` search in document

- Case-insensitive, as you type, Scintilla's own search (`SCI_SEARCHINTARGET`).
- Large documents are searched in **1 MB steps**, as many as fit in **~15 ms**, then the
  message loop runs (timer). Results appear as found; a **"Searching… N%"** row shows progress.
- **Typing cancels** the running search and starts a new one.
- Debounce: **300 ms** for documents over **64 MB**, otherwise **150 ms**.
- `/g` and `/b` preview: the editor follows the selected row; Escape restores the
  previous position, Enter keeps the new one.

## `/t` text transforms

- Act on the **selection, or the whole document** when nothing is selected, as **one undo step**;
  the result stays selected.
- UPPER/lower case, Base64 and URL encode/decode, JSON pretty/compact (uses the
  editor's indentation and line ends), sort lines (asc/desc/natural), remove duplicates.
- Transforms that don't apply are greyed out with the reason. Text is handled as UTF-8.
  Over 1 MB the transform is only computed on Enter.

## Storage

`CommandPalette.ini` in the plugin config folder: `[Usage]` (count + recency per
command/language/transform, max 300) and `[Sessions]` (max 30).

## Design

- `src/core/` is UI-free and unit-tested: `Query` (prefixes, chips), `Matcher`
  (scoring, hits), `PathQuery`, `TextTransforms`, `MenuText`, `UsageHistory`.
- `src/plugin/`: `Palette` (glue, settings), `Providers` (what each mode lists and does),
  `PaletteDlg` (popup, owner-drawn list, dark mode, DPI).
- Ranking constants live in `Matcher.cpp`; change them together with `tests/test_matcher.cpp`.

## Decided against

- A separate find plugin: considered and declined for now; `/g` covers quick in-document search.
