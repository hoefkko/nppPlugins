# Notepad++ plugins: Document Pane, Command Palette and Log Lexer

Three independent Notepad++ plugins that share some code. Document Pane and Command Palette work well together.

| Plugin | What it is |
|---|---|
| [Document Pane](DocumentPane/README.md) | A dockable *Documents* panel like Kate's: every open document in one list, live updates, recently used shading, sorting, filtering, close buttons, drag and drop, multiple selection. |
| [Command Palette](CommandPalette/README.md) | A floating search box for every menu command (plugins included), with fuzzy matching and prefixes for documents (`/d`), lines (`:42`), files (`/f`), languages (`/l`), sessions (`/s`), bookmarks (`/b`), searching the document (`/g`), text transforms (`/t`), recent files (`/r`) and help (`/?`). |
| [Log Lexer](LogLexer/README.md) | A **Log** language for `.log` and `.nlog` files: the first level word on a line (info, debug, warn, error, fatal) colours the rest of the line, with a light and a dark colour set that follow the Notepad++ theme. |

Each plugin is its own DLL and works on its own. When both are installed, Command Palette's
`/d` shows the documents in Document Pane's order with its names and state icons, through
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

## Install

1. Close Notepad++.
2. In the Notepad++ installation folder (e.g. `C:\Program Files\Notepad++\`), create
   `plugins\DocumentPane\`, `plugins\CommandPalette\` and/or `plugins\LogLexer\`.
3. Copy `DocumentPane.dll`, `CommandPalette.dll` and/or `LogLexer.dll` into its folder (64-bit DLLs for
   64-bit Notepad++). Log Lexer writes its styles file (`plugins\Config\LogLexer.xml`) itself
   on the first start (see [its README](LogLexer/README.md#install)).
4. Start Notepad++. The commands are under **Plugins → Document Pane** and
   **Plugins → Command Palette**; give the ones you use a shortcut in
   **Settings → Shortcut Mapper → Plugin commands**.

## Third-party code

- Notepad++ plugin API headers and the plugin template's dialog classes (`Shared/npp/`),
  GPL-3.0-or-later, © Don Ho and contributors.
- Scintilla's interface headers (`Shared/npp/Scintilla.h`, `Sci_Position.h`, `ILexer.h`),
  © Neil Hodgson, under the [Scintilla license](https://www.scintilla.org/License.txt).
- [doctest](https://github.com/doctest/doctest) (`Shared/third_party/doctest.h`), MIT license.
