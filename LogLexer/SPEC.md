# Log Lexer: specification

What the plugin does and why. User-facing details are in `README.md`.
When this file and the code disagree, fix one of them on purpose; don't let them drift.

## Purpose

Replace the *Log (Dark)* and *Log (Light)* user-defined languages with a real Scintilla
lexer, so log files are coloured by level with one language that follows the theme,
instead of two UDLs that each hard-code their own colours.

## Scope

- Notepad++ 8.6.5+, Unicode, x64 (x86 and ARM64 from the same sources).
- One DLL: `plugins\LogLexer\LogLexer.dll`, a Lexilla `ILexer5` lexer exported through
  `GetLexerCount`, `GetLexerName`, `GetLexerFactory`, `CreateLexer` (undecorated via `LogLexer.def`).
- A **Log** language for `.log` and `.nlog`. Menu: About only.

## Rules

Derived from the UDLs' level-word rules:

- The **first** level word on a line colours from there to the end of the line (line end
  included). Text before it keeps the default colour.
- Levels: Info (`info…`, `qInfo`), Debug (`debug…`, `qDebug`), Warning (`warn…`,
  `qWarning`), Error (`error…`, `failure…`, `qCritical`), Fatal (`critical…`, `fatal…`, `qFatal`).
  Case is ignored.
- **Word-start matching**: a word counts when it *starts* with a level word (`warning`,
  `errors` yes; `NoErrors`, `MyErrorHandler`, `my_error` no). This is a deliberate
  difference from the UDLs, which matched anywhere.
- Short words `err`, `fail`, `crit` only count right after `[ ( < |`, or as the whole word
  right before `] ) > | :`, so `[ERR]` counts and "this will fail" does not.
- An opening `[ ( < |` right before the word is coloured with it (`[INFO]` as a whole).
- Only the first 64 KB of a line are searched.

## Colours

- Two sets in `config/LogLexer.xml`: light = styles 1–5, dark = styles 11–15, both editable
  in the Style Configurator. Style 0 uses the theme's default colours.
- The set is chosen from the **editor background** (`NPPM_GETEDITORDEFAULTBACKGROUNDCOLOR`),
  not from the dark-mode flag, so a dark theme in light mode gets the dark set.
- Re-evaluated on `NPPN_READY`, `NPPN_WORDSTYLESUPDATED`, `NPPN_DARKMODECHANGED` via the
  lexer property `lexer.log.dark`; a lexer whose set changes restyles its document.

## Config file

Notepad++ refuses a lexer plugin without `plugins\Config\LogLexer.xml`. The DLL embeds
`config/LogLexer.xml` and, on start, **writes it if it is missing**: to
`%AppData%\Notepad++\plugins\Config\`, or to the Notepad++ folder for a portable install
(`doLocalConf.xml`). An existing file is **never overwritten**, so user style changes
survive; this also means edits to the built-in XML don't reach existing users.

## Design

- `src/core/` has no Win32 code and is unit-tested: `LogLevels` (rules, style numbers,
  dark test) and `LogLexer` (the `ILexer5`, tested on a fake document).
- `src/plugin/PluginMain.cpp`: plugin functions, notifications, writing the XML, Lexilla exports.
- Style numbers in `LogLevels.h` and `config/LogLexer.xml` must stay in sync.
