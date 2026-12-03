# NppPlugins: working rules

Three independent Notepad++ plugins in one repository: **DocumentPane**, **CommandPalette**
and **LogLexer**. Before changing a plugin, read its `SPEC.md` (what it does and why) and
`README.md` (user-facing behaviour). Keep both in step with the code you change.

## Layout

- `<Plugin>/src/core/`: UI-free logic, no Win32 calls, unit-tested.
- `<Plugin>/src/plugin/`: Win32 side (dialogs, notifications, menu).
- `<Plugin>/tests/`: doctest tests for that plugin's core.
- `Shared/common/`: code used by more than one plugin (`NppApi`, `Theme`, `IconCache`,
  `IniFile`, `StringUtil`, `Color`, `DocumentPaneInterop.h`). Put shared code here, not in a plugin.
- `Shared/npp/`: Notepad++/Scintilla API headers and the template's dialog classes. Treat
  as third-party; update from upstream, don't edit by hand.
- `Shared/res/`: icons used by several plugins. `Shared/third_party/`: doctest.
- `tools/gen_vs.py` writes `NppPlugins.sln` and the `.vcxproj` files; `tools/gen_icons.py`
  draws the icons (outputs are checked in).

## Rules

- **After adding, removing or renaming a source file, run `python tools/gen_vs.py`.**
  Don't hand-edit the `.sln`/`.vcxproj` files. Also add the file to the plugin's
  `CMakeLists.txt`, which lists sources by name.
- **Builds must be warning-free in MSVC** (`/W4 /permissive-`, VS 2022, x64 Release and
  Debug). Fix warnings, don't silence them with pragmas unless the warning is in third-party code.
- C++20, plain Win32, Unicode (`-W` APIs, `wchar_t`). No MFC, Qt, .NET or new dependencies.
- **Pure logic gets doctest tests** in `tests/`, and goes in `src/core/` so it builds and
  tests on Linux too (`cmake -S . -B build -DNPPPLUGINS_BUILD_PLUGINS=OFF`).
- **Identify Notepad++ commands by command ID (`menuCmdID.h`), never by menu text**, so
  everything works in every Notepad++ UI language.
- All `NPPM_*` and Scintilla messages go through `Shared/common/NppApi`.
- All UI strings live in the plugin's `src/plugin/Strings.h` (English only for now).
- Follow the real Notepad++ API over any spec; record each such case (DocumentPane:
  `DEVIATIONS.md`, others: their README's API notes). Never guess silently.
- Support dark mode and per-monitor DPI in any new UI.
- No default shortcuts; users assign them in the Shortcut Mapper.
- New files start with the same header as the existing ones (plugin name, copyright, `SPDX-License-Identifier: GPL-3.0-or-later`).
- Don't break `DocumentPaneInterop.h` for older Command Palette builds; bump
  `kInteropVersion` only for incompatible changes.

## Personal information

- **No names, e-mail addresses, user-profile paths (`C:\Users\<name>\…`), machine names
  or other personal or sensitive details in any file**: code, comments, tests, docs,
  project files, config. Write "the user", or use `%AppData%`, `%USERPROFILE%` or relative
  paths instead. Copyright lines say "Document Pane contributors".
- Third-party notices that are already there (e.g. Scintilla's copyright) stay as they are.

## How the project is built and tested

- Built in **Visual Studio 2022** from `NppPlugins.sln` (Release | x64). DLLs land in
  `bin\x64\Release\<Plugin>\<Plugin>.dll`.
- Installed by copying each DLL into `C:\Program Files\Notepad++\plugins\<Plugin>\`
  (Notepad++ must be closed; the folder needs admin rights).
- Manual checks follow the checklist in each plugin's README.

## Plugin-specific notes

- **CommandPalette:** ranking constants are in `src/core/Matcher.cpp`; change them only
  together with `tests/test_matcher.cpp` and the ranking section of `SPEC.md`.
- **LogLexer:** style numbers in `src/core/LogLevels.h` and `config/LogLexer.xml` must
  match. The plugin never overwrites an existing `LogLexer.xml`, so after changing the
  built-in XML, delete `%AppData%\Notepad++\plugins\Config\LogLexer.xml` to test it.
