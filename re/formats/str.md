# String resources (`.str`)

Status 2026-11-28: read by the port (`retro68/Tech/namedres/resstr.cpp`,
host test `tests/host/sdesc_test.cpp`). In 1.37 the parser is
`resstr.obj` (tech `libsrc\namedres`), class `cStringResource`; the game
strings (`gamestr.obj`, docs/findings.md "Game strings") bind tables of
type "String" through the resource manager.

## Where

`res/strings.crf` (zip, `crf.md`): `MISSFLAG.STR`, `PLAYCMD.STR` at the
root and `german/` OBJDESCS, OBJNAMES, PLAYACT, PLAYHINT, PLAYINPT,
SCRCONV, TITLES. The language's folder (config `language`) is searched
first; names are caseless. `intrface.crf` and `books.crf` carry more
`.str` files (menus, books).

## Text format

Plain 8-bit text (Windows-1252 for German), any line ends:

```
// comment to the line's end
/* block
   comment */
Name_Apple: "text"
key : "two\nlines \"quoted\" and a long one \
continued"
```

- Entry: a name of letters, digits and `_` (at most 64 characters,
  else the line is skipped), blanks, `:`, blanks, then a quoted string.
  Lines that do not start like that are skipped to their end; a value
  that does not start with `"` skips the line (no entry).
- Blanks between tokens: space, tab, CR, LF and both comment forms; a
  lone `/` is not a comment.
- Escapes in the string: `\n` newline, `\t` tab, a backslash before LF
  (or CR LF) continues the string on the next line without a line
  break, any other escaped character stands for itself (`\"`, `\\`).
  Real line breaks inside the quotes are kept.
- A name that comes again replaces the earlier string. A string the
  file's end cuts off is not added.

## Reading functions (Dromed.exe 1.37)

| Address | Function |
|---|---|
| 0x00647ED0 | `SkipLine`: to after the next LF |
| 0x00647F20 | `SkipWhitespace`: blanks and comments, the next character left unread |
| 0x00647FF0 | `GetStrName`: the next `name:` |
| 0x006483A0 | `LoadData`: parses the stream (Getc, unget by SetPos) into a text block grown by 0x10000 bytes and a caseless index name -> offset |
| 0x006488A0 | `StringLock`: the string of a name, NULL if none |
| 0x00648940 | `StringUnlock` |
| 0x00648950 | `StringExtract`: copy at most size - 1 characters |

The port reads the stream into memory first (inflated zip members
cannot be stepped back cheaply) and parses that buffer the same way.
