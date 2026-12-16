# Notepad++ plugins: Document Pane, Command Palette and Log Lexer

Three plugins that make Notepad++ easier to use when you work with many files, many commands
or long log files. Install the ones you want: each works on its own, and Document Pane and
Command Palette work well together.

| Plugin | The problem | What it does |
|---|---|---|
| [Document Pane](#document-pane) | With many files open, the tab bar scrolls and names are hard to find. | Lists every open document in a side panel that you can sort, filter and clean up. |
| [Command Palette](#command-palette) | Commands are spread over many menus, and who remembers all the shortcuts? | One search box for every menu command, open document, line, file and more. |
| [Log Lexer](#log-lexer) | Errors are hard to spot in a wall of log text. | Colours each log line by its level, in light and dark themes. |

To get started, see [Install](#install). The recordings below use made-up files.

## Install

1. Close Notepad++.
2. In the Notepad++ installation folder (e.g. `C:\Program Files\Notepad++\`), create
   `plugins\DocumentPane\`, `plugins\CommandPalette\` and/or `plugins\LogLexer\`.
3. Copy `DocumentPane.dll`, `CommandPalette.dll` and/or `LogLexer.dll` into its folder (64-bit DLLs for
   64-bit Notepad++). Log Lexer writes its styles file (`plugins\Config\LogLexer.xml`) itself
   on the first start (see [its README](LogLexer/README.md#install)).
4. Start Notepad++. The commands are under **Plugins → Document Pane** and
   **Plugins → Command Palette**; Log Lexer adds **Language → Log**.

There is no ready-made download yet: [build](#build) the DLLs first.

## Document Pane

A dockable **Documents** panel with one row for each open document.

![Document Pane: switching files, unsaved changes, filtering and the menu for several selected files](docs/images/document-pane.gif)

**How to use it**

1. Open the panel with **Plugins → Document Pane → Show Document Pane**, or its toolbar button.
2. Click a row to switch to that file. Hover over it to see the full path, the last edit and the creation date.
3. Type in the **Filter** field to shorten the list. Part of a name is enough; with a forward slash
   the folder counts too (`server/` shows everything in a folder named `server`).
4. Select several files with **Ctrl+click** or **Shift+click**, then right-click to close, save or
   move them together, or to copy their full paths.
5. Right-click → **Sort By** to change the order: name, path, opening order, last edit, your own
   order (drag the rows) or the order of the tabs.

**What the rows show**

| You see | It means |
|---|---|
| Asterisk and bold name | The file has unsaved changes. |
| Small lock on the icon | The file is read-only. |
| Bar at the start of the row | You edited the file recently; the stronger the colour, the more recently. |
| Background tint | You viewed the file recently; the stronger the colour, the more recently. |
| Dimmed folder after the name | Another open file has the same name; the folder tells them apart. |

**Close Untitled Documents** cleans up new documents you never saved: empty ones close at once, and
for the ones with text it asks first. Colours, sorting and the close button are in **Settings…**.

All features: [Document Pane README](DocumentPane/README.md)

## Command Palette

One search box for everything, like the command palette in VS Code.

![Command Palette: finding a command, formatting JSON, switching documents and searching](docs/images/command-palette.gif)

**How to use it**

1. Open it with **Plugins → Command Palette → Command Palette**. You will use it a lot, so give it a
   shortcut (see [Shortcuts](#shortcuts)).
2. Type a part of what you are looking for. A few letters are enough: `fif` finds *Find in Files*.
3. Choose with **Up** and **Down**, and press **Enter** to run it. **Escape** goes back.

Start with a prefix to search for something other than a command:

| Type | To |
|---|---|
| `/d name` | switch to an open document |
| `:42` | go to line 42 (`:42:10` for column 10 as well) |
| `/g text` | search in the current document; the editor follows the selected match |
| `/f name` | open a file from the current document's folder, or type another path |
| `/t name` | change the selected text, or the whole document: upper and lower case, JSON, Base64, URL encoding, sort lines, remove duplicate lines |
| `/l name` | set the language (syntax highlighting) |
| `/b text` | jump to a bookmarked line |
| `/r name` | reopen a recent file |
| `/s name` | load or save a session |
| `/?` | see this list in the palette |

All features: [Command Palette README](CommandPalette/README.md)

## Log Lexer

Adds a **Log** language to Notepad++ that colours each line by its level: info, debug, warning,
error or fatal.

![Log Lexer: log lines coloured by level, in a light and a dark theme](docs/images/log-lexer.gif)

**How to use it**

1. Open a `.log` or `.nlog` file. The colours are there at once.
2. For a file with another extension, choose **Language → Log**.
3. To change the colours, go to **Settings → Style Configurator → Log**. There is one set for light
   and one for dark themes, and the plugin picks the right one.

The first level word on a line decides the colour. Common forms such as `[ERR]`, `WARN` and `fail:`
are recognised, and words that only contain a level word, such as `NoErrors`, are not.

All rules and colours: [Log Lexer README](LogLexer/README.md)

## Shortcuts

The plugins don't set any shortcuts, so they never take over one you already use. Assign your own in
**Settings → Shortcut Mapper → Plugin commands**. Good candidates are *Command Palette*,
*Go to Document*, *Filter Documents*, *Previous Document* and *Next Document*.

## About the plugins

Each plugin is its own DLL and works on its own. When both are installed, Command Palette's
`/d` shows the documents in Document Pane's order with its names and states, through
Notepad++'s plugin-to-plugin messages (`NPPM_MSGTOPLUGIN`, see
`Shared/common/DocumentPaneInterop.h`).

- Notepad++ 8.6.5 or newer, Unicode, x64 (ARM64 and x86 build from the same sources)
- C++20, plain Win32, no MFC/Qt/.NET
- License: GPL-3.0-or-later (see `LICENSE`)

## Layout

```
NppPlugins.sln         Visual Studio 2022 solution with the three plugins
CMakeLists.txt         CMake build of the plugins and their unit tests
DocumentPane/          the Document Pane plugin (project, sources, icons, tests, README)
CommandPalette/        the Command Palette plugin (project, sources, icons, tests, README)
LogLexer/              the Log Lexer plugin (project, sources, styles XML, tests, README)
docs/images/           the recordings in this README
Shared/
  common/              code used by both: NppApi (Notepad++ messages), Theme (dark mode
                       colours), IconCache, IniFile, StringUtil, colours, the interop header
  npp/                 Notepad++ plugin API headers and the plugin template's dialog classes
  res/                 document state icons used by both
  third_party/         doctest
tools/
  gen_icons.py         draws all icons (Python 3 + Pillow); the results are checked in
  gen_vs.py            writes NppPlugins.sln and the .vcxproj files from the source folders
```

## Build

### Visual Studio 2022

Open `NppPlugins.sln`, pick **Release | x64** (or x86/ARM64) and build. The DLLs go to

```
bin\x64\Release\DocumentPane\DocumentPane.dll
bin\x64\Release\CommandPalette\CommandPalette.dll
bin\x64\Release\LogLexer\LogLexer.dll
```

After adding or removing source files, run `python tools/gen_vs.py` to update the projects.

### CMake

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Use `-A ARM64` or `-A Win32` for the other architectures. The unit tests
(`DocumentPaneTests`, `CommandPaletteTests`, `LogLexerTests`) cover the UI-free code and also build on
Linux/macOS:

```sh
cmake -S . -B build -DNPPPLUGINS_BUILD_PLUGINS=OFF && cmake --build build && ctest --test-dir build
```

## Third-party code

- Notepad++ plugin API headers and the plugin template's dialog classes (`Shared/npp/`),
  GPL-3.0-or-later, © Don Ho and contributors.
- Scintilla's interface headers (`Shared/npp/Scintilla.h`, `Sci_Position.h`, `ILexer.h`),
  © Neil Hodgson, under the [Scintilla license](https://www.scintilla.org/License.txt).
- [doctest](https://github.com/doctest/doctest) (`Shared/third_party/doctest.h`), MIT license.
