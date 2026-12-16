# Log Lexer for Notepad++

Highlights log files by level, like the *Log (Dark)* and *Log (Light)* user-defined
languages it replaces, but as a real Scintilla lexer: a **Log** entry in the Language menu
for `.log` and `.nlog` files, with a light and a dark colour set that follow the
Notepad++ theme.

- Notepad++ 8.6.5 or newer, Unicode, x64 (ARM64 and x86 build from the same sources)
- C++20, plain Win32, a Lexilla `ILexer5` lexer
- License: GPL-3.0-or-later (see `../LICENSE`)
- Works on its own; part of the [NppPlugins](../README.md) repository next to
  [Document Pane](../DocumentPane/README.md) and [Command Palette](../CommandPalette/README.md).

## What it colours

The first level word on a line colours the rest of that line, line end included. Text
before it keeps the normal colour.

| Level | Words (case is ignored) | Light | Dark |
|---|---|---|---|
| Info | `info…` (info, information), Qt's `qInfo` | `#006E28` | `#27AE60` |
| Debug | `debug…`, `qDebug` | `#0057AE` | `#2980B9` |
| Warning | `warn…` (warn, warning), `qWarning` | `#B08000` | `#C45B00` |
| Error | `error…`, `failure…`, `qCritical`, and `err`/`fail` next to a bracket | `#BF0303` | `#DA4453` |
| Fatal | `critical…`, `fatal…`, `qFatal`, and `crit` next to a bracket | bold `#BF0303` on `#F7E6E6` | bold `#FFFFFF` on `#B71C1C` |

- A word counts when it **starts** with one of these: `warning`, `errors` and `Information`
  count, `NoErrors`, `MyErrorHandler` and `my_error` do not.
- The short words `err`, `fail` and `crit` only count right after `[ ( < |`, or as the whole
  word right before `] ) > | :`. So `[ERR]`, `<crit>`, `fail:`, `|err|` and `[failed]` count;
  "this will fail" does not.
- An opening `[ ( < |` right before the word is coloured too, so `[INFO]` is coloured as a whole.
- Only the first 64 KB of a very long line are searched.

### Differences from the UDLs

The rules and colours are the same, with these exceptions:

- The UDLs (Notepad++ user-defined languages) match the words anywhere, also inside other
  words (`NoErrors`, `MyErrorHandler`). The lexer only matches at the start of a word.
- `[ERROR]` and `[FAIL…]` were coloured from the bracket in the UDLs but `[INFO]` was
  not. Now an opening bracket is always coloured with its word.
- The UDLs set their own text and background colours. The lexer uses the theme's
  default text colour and background, and only sets the level colours (plus the Fatal
  background).
- Fatal in the dark set is white on red. The UDL had green text, which reads as "OK".

## Light and dark colours

Both colour sets are in **Settings › Style Configurator › Log**: `INFO` … `FATAL` (styles 1–5)
are the light set, `INFO (DARK)` … `FATAL (DARK)` (styles 11–15) the dark set. The plugin
uses the dark set when the editor background (*Global Styles › Default Style*) is dark.
This works with Notepad++'s dark mode and with any dark theme, and it switches when you
change the theme or dark mode. `DEFAULT` uses the theme's colours (its colours are
switched off; set them in the Style Configurator to override).

Notepad++ saves Style Configurator changes for this language to the plugin's
`LogLexer.xml`, not to the theme file. A theme file can also hold its own
`<LexerType name="Log">` block; Notepad++ then uses that one instead.

## Install

1. Close Notepad++.
2. Copy `LogLexer.dll` to `<Notepad++ folder>\plugins\LogLexer\LogLexer.dll`.
3. That's all for the styles file: Notepad++ refuses a lexer plugin without
   `plugins\Config\LogLexer.xml`, so on its first start the plugin writes the copy built
   into the DLL (from `config\LogLexer.xml`) to `%AppData%\Notepad++\plugins\Config\`
   (for a portable Notepad++ with `doLocalConf.xml`: `<Notepad++ folder>\plugins\Config\`).
   An existing file is never overwritten, so your Style Configurator changes stay; delete
   it to get the built-in colours back.
4. If you imported the *Log (Dark)* or *Log (Light)* UDL, remove it or clear `log` from its
   extensions (*Language › User Defined Language › Define your language…*, *Ext.*). A UDL's
   extensions win over a lexer plugin's.
5. Start Notepad++ and open a `.log` file; the status bar shows *Log*. Other files:
   **Language › Log**.

**Plugins › Log Lexer › About Log Lexer** shows the version.

## Architecture

```
src/core/      no Win32 code, unit-tested
  LogLevels      the rules: which level a line has and where its colour starts;
                 style numbers of both sets; dark background test
  LogLexer       the Scintilla ILexer5 object: styles each line from its start
src/plugin/    Win32
  PluginMain     plugin functions (About menu, theme notifications, writing a missing
                 LogLexer.xml) and the Lexilla functions GetLexerCount, GetLexerName,
                 GetLexerFactory, CreateLexer
  LogLexer.def   exports the Lexilla functions undecorated (they are __stdcall)
config/
  LogLexer.xml   the Log language (extensions) and both colour sets; built into the DLL
tests/         doctest unit tests (rules, and the lexer on a fake Scintilla document)
```

How the colour set is chosen: `CreateLexer` asks Notepad++ for the editor background
(`NPPM_GETEDITORDEFAULTBACKGROUNDCOLOR`) every time it creates a lexer, which Notepad++
does whenever a Log document is shown. After a theme or style change
(`NPPN_WORDSTYLESUPDATED`, `NPPN_DARKMODECHANGED`) and at start-up (`NPPN_READY`) the
plugin sets the lexer property `lexer.log.dark` on both views; a lexer whose set changes
asks Scintilla to restyle its document.

## Manual test checklist

- [ ] Without any `LogLexer.xml`, Notepad++ starts without a plugin error and the file
      appears in `%AppData%\Notepad++\plugins\Config\`.
- [ ] Notepad++ starts without a plugin error; **Language** has **Log**; a `.log` and a
      `.nlog` file open as Log.
- [ ] A line with each level word, `[INFO]`, `[ERR]`, `<crit>`, `fail:`, `qCritical()`,
      `NoErrors`, "this will fail": colours as in the table.
- [ ] Fatal lines are bold with the tinted background.
- [ ] Switch Notepad++ dark mode on and off (Settings › Preferences › Dark Mode): the open
      Log documents in both views switch colour sets, and so does a Log document in a
      background tab once it is shown.
- [ ] Choose a dark theme in light mode (e.g. *Obsidian*): the dark set is used.
- [ ] Change a colour in the Style Configurator, Save & Close, restart: the change stays.
- [ ] Type a level word in the middle of a line, and undo: the line restyles at once.
- [ ] A large log (100 MB) opens and scrolls smoothly.
