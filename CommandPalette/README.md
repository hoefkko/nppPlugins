# Command Palette for Notepad++

One search box for everything in Notepad++, like *Find Action* in JetBrains IDEs or the
command palette in VS Code. It opens as a light popup in the middle of the Notepad++
window. Start typing to find any menu command, including the commands of other plugins,
or type a prefix to switch documents, jump to a line, open a file, transform the selected
text, change the language, load a session and more.

- Notepad++ 8.6.5 or newer, Unicode, x64 (ARM64 and x86 build from the same sources)
- C++20, plain Win32
- License: GPL-3.0-or-later (see `../LICENSE`)
- Works on its own. With [Document Pane](../DocumentPane/README.md) installed, `/d` lists
  the documents in the panel's order with the panel's names and states.

## Using it

**Plugins → Command Palette**

| Command | Opens the palette with |
|---|---|
| Command Palette | an empty box: search menu commands |
| Go to Document | `/d ` |
| Go to Line | `:` |
| Search in Document | `/g ` |
| Open File | `/f ` |
| Transform Text | `/t ` |
| About | version and license |

There are no default shortcuts; assign them in **Settings → Shortcut Mapper → Plugin
commands**. Ctrl+Shift+P, for example, is free in a default Notepad++.

In the popup: type to filter. **Up/Down**, **PgUp/PgDn** or **Tab/Shift+Tab** move the
selection (in `/f`, Tab completes the selected name instead), **Enter** or a click runs it,
**Escape** or a click anywhere else closes the popup.

With an empty box, the commands you ran last are listed first under *Recently used*,
followed by all commands in menu order.

**Fuzzy matching.** Each word you type matches a piece of a name (`wrap`), or its letters
in order starting at a word start: `dpc` finds *DocumentPaneDlg.cpp*, `sl` finds *Sort Lines*,
`fif` finds *Find in Files*. Upper case letters, digits and characters after `.`, `_`, `-` or
a space start words. Ranking, best first: the name starts with what you typed; the typed
letters are the initials of the words (`of` puts *Open File* first, words that follow each
other before ones with a word skipped); a whole word (*Show End **of** Line*); the start of
a word; letters partly at word starts; a piece inside a word (*C**of**feeScript*); a match
in the menu path only. Among equal matches the shorter name comes first, and commands you
used before get a small nudge (from two typed letters on: a single letter matches so much
that the shortest names should win). The matched letters are shown in bold and the accent colour.
In `/d` an asterisk before the name means unsaved changes, and a small lock on the icon read-only.

**Live preview.** In `/g` and `/b` the editor follows the selected row: it scrolls to the
line and selects the match. Escape (or removing the chip) puts the editor back where it was;
Enter keeps the new position. Clicking into the editor also closes the palette, and the
click decides where the cursor goes.

A prefix typed at the start of the box turns into a **chip** as soon as you type it:
`/d` becomes a *Documents* chip with its icon, `:` a *Line* chip, and so on (no space
needed; a space typed right after the chip is ignored). The placeholder after it tells
you what to type (*Search open documents…*). To leave the scope:

- **Backspace** with the cursor right after the chip removes it. If nothing was typed yet,
  `/` stays in the box with the list of prefixes, so typing another letter picks the right one.
- **Escape** removes the chip and the text; the next Escape closes the popup.
- Click the **×** on the chip to remove it and keep what you typed.

### What you can type

| Typed | Lists | Enter |
|---|---|---|
| *(no prefix)* | every enabled command of the menu bar, including plugin menus, with its menu path, shortcut and a check mark for options that are on | runs the command. Commands you use are ranked higher next time |
| `/d name` | open documents (Document Pane's order when it is installed, otherwise the tab order) | switches to the document |
| `:42` / `:42:10` | the target line with a preview of its text | goes to line 42 (column 10) |
| `:` | where the cursor is and how many lines the document has | |
| `/f name` | the files and folders in the current document's folder; `src\pl`, `..\docs\`, `C:\dev\` or `%APPDATA%\` list another folder (relative paths start at the document's folder) | opens the file, or goes into the folder. **Tab** completes the selected name |
| `/t name` | text transforms for the selection, or for the whole document when nothing is selected: UPPER CASE, lower case, Base64 encode/decode, URL encode/decode, JSON pretty-print and compact, sort lines (ascending/descending, natural order), remove duplicate lines. Transforms that do not apply (e.g. Base64 decode of plain text) are greyed out with the reason | replaces the text in one undo step and keeps it selected |
| `/l json` | languages from the Language menu, user-defined languages too; the current one is marked | sets the language and highlighting |
| `/s name` | sessions you loaded or saved through the palette, other session files in the same folders, *Load session from file…*, *Save current session as…* | loads (or saves) the session |
| `/b text` | bookmarked lines of the current document with their text (also `/b 120` by line number); the editor previews the selected line | jumps to the line |
| `/g text` | the lines of the current document that contain the text (case-insensitive, as you type, up to 1,000 lines), the text highlighted; the editor previews the selected match. Large documents are searched in steps of about 15 ms: results appear as they are found, a *Searching… 37%* row shows the progress, and typing on starts a new search at once | jumps to the match and selects it |
| `/r name` | Notepad++'s recent files list, most recent first | reopens the file |
| `/?` | all prefixes; Enter on one puts it into the box | |

Words in the search text can come in any order: `wrap word` finds *View › Word wrap*.
Matches in the name count more than matches in the menu path or folder.

## Settings file

`CommandPalette.ini` in Notepad++'s plugin config folder
(`%AppData%\Notepad++\plugins\config\` for a normal installation) keeps:

- `[Usage]`: how often and how recently you ran each command, language and text transform
  (by menu path and name, at most 300),
- `[Sessions]`: the session files you loaded or saved through the palette (at most 30).

## Notes on the Notepad++ API

- **Menu commands** are read from the menu bar (`NPPM_GETMENUHANDLE`) when the popup opens
  and run with `WM_COMMAND`, exactly as if they were clicked. Disabled (grayed) commands are
  left out. Notepad++ keeps the *Edit › On Selection* commands (open file, open folder, search
on internet) and *Redact Selection* enabled without a selection; the palette hides them
until something is selected. The ~50 code pages of *Encoding › Character sets* are left out
too. All of these are recognised by their command IDs, not by menu text, so this works with
every Notepad++ UI language. The recent-file entries and the Window menu's document list are left out of the
  plain search because `/r` and `/d` cover them.
- **Languages** come from the Language menu, because Notepad++ has no message that lists
  user-defined languages. Languages hidden in *Preferences → Language* are not in that menu
  and therefore not in `/l` either.
- **Sessions**: Notepad++ keeps no list of saved session files. The palette remembers the
  ones loaded or saved through it and also lists the other valid session files in the same
  folders (checked with `NPPM_GETNBSESSIONFILES`). Sessions loaded with *File → Load Session…*
  are not seen until you load or save one of them once through the palette.
- **Bookmarks** use Notepad++'s bookmark marker 20 (24 in older versions; the palette checks
  which one is defined).
- **Recent files** are read from the File menu, so they show what that menu shows
  (Notepad++ may shorten long paths there, depending on *Preferences → Recent Files History*).
- **Searching (`/g`)** uses Scintilla's own search (`SCI_SEARCHINTARGET`) on 1 MB pieces of
  the document, as many as fit in 15 ms, then hands back to the message loop through a
  `WM_TIMER`. Timer messages come after keyboard and paint messages, so the popup never
  waits for a search. In documents over 64 MB, the search starts 300 ms after the last key
  press instead of 150 ms.
- **Text transforms** work on UTF-8: in an ANSI document the text is converted to UTF-8 and
  back, so characters the code page cannot hold become `?`. Base64 and URL encoding always
  encode the UTF-8 bytes. JSON pretty-print uses the editor's indentation (tabs or spaces
  and their width) and line ends, and copies numbers and strings exactly as written. For
  more than 1 MB of text the transform is worked out only after Enter; if it does not apply,
  a message says so.
- **Files** are listed with `FindFirstFileEx`, at most 5,000 per folder. Hidden and system
  files are shown dimmed. A new document has no folder: `/f` then starts at the current directory.
- **Documents** come from Document Pane through `NPPM_MSGTOPLUGIN` when it is installed
  (see `../Shared/common/DocumentPaneInterop.h`). Without it, the palette reads the tabs of
  both views; the modified/read-only state then comes from the tab icons (best effort).

## Architecture

```
src/core/      UI-free, unit-tested
  Query          prefix parsing (/d, :42:10, /f, /l, /s, /b, /g, /t, /r, /?) and scope chips
  Matcher        word and fuzzy matching, scoring, matched characters
  PathQuery      /f: folder part, name, Tab completion
  TextTransforms /t: Base64, URL, JSON, sorting, duplicates
  MenuText       "&Save\tCtrl+S" -> "Save" + "Ctrl+S", recent-file numbers
  UsageHistory   how often / how recently entries were used
src/plugin/    Win32
  Palette        plugin glue, settings, snapshots
  Providers      what each mode lists and what Enter does
  PaletteDlg     the popup (search box + owner-drawn list), dark mode, DPI
  Strings.h      all UI strings (English)
tests/         doctest unit tests
```

## Manual test checklist

- [ ] Open the palette from a shortcut; it is centred over Notepad++, the box has the focus.
- [ ] Plain search: `word wrap`, `wrap word`, `save` (shortcut shown), a plugin command; run one
      that opens a dialog (e.g. *Find…*). Run a command twice, reopen: it is at the top for an empty box.
- [ ] A checked option (e.g. *View › Word wrap* when on) shows ✓.
- [ ] `/d` with and without Document Pane installed; Enter switches; a modified document has an
      asterisk before its name, a read-only one a small lock in the corner of its icon.
- [ ] `:`, `:42`, `:42:10`, a line beyond the end, `:abc`.
- [ ] `/l json`, `/l` + a user-defined language; the current language is marked.
- [ ] `/s`: Save current session as…, then reopen `/s`: it is listed with its file count; load it.
- [ ] `/b` with and without bookmarks; `/g` in a large file (typing stays smooth), Enter selects the match.
- [ ] `/r` after closing a few files.
- [ ] `/?`, Enter on a prefix (also `/f` and `/t`).
- [ ] Fuzzy: `dpc`, `sl` (Sort Lines), `fif`; the matched letters are bold and blue, also on a
      long, cut-off menu path and on the selected row.
- [ ] Empty box after running a few commands: *Recently used* on top, then *All commands*.
- [ ] `/f`: the document's folder; `..`; Tab on a folder goes into it, Tab on a file completes
      it; `C:\`, `%TEMP%\`, a folder that does not exist; Enter opens a file. A new document.
- [ ] `/t` on a selection and without one: each transform, undo (one step). Base64 decode on
      plain text is greyed out; JSON on invalid text is greyed out; a read-only document; a
      column selection.
- [ ] Preview: `/g foo` and Down/Up scroll the editor; Escape puts the cursor and scroll
      position back; Enter keeps it; `/b` the same; click into the editor while previewing.
- [ ] Chips: `/d` becomes a Documents chip at once (a space after it is ignored), `:` a Line
      chip, pasting `/l json` gives a Language chip with `json`. Backspace after an empty chip
      leaves `/`; Backspace after
      a chip with text keeps the text. Escape twice: chip, then close. × removes the chip (hover
      shows a hand cursor), also in dark mode.
- [ ] Escape, clicking into the editor (closes), Notepad++ dark mode, 150 % DPI, a long menu path.
