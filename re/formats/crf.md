# Resource archives (`res/*.crf`)

Status 2026-11-07: plain zip archives (PKZIP 2.0), read with Python's
`zipfile`. The engine's reader is the tech library `namedres` (zip
resource sets).

| Archive | Contents | Compression |
|---|---|---|
| `fam.crf` | world textures, one folder per family (`txlist.md`) | Deflate |
| `obj.crf` | object models `.bin` (1078), their textures `.gif`/`.pcx` | mixed Deflate/stored |
| `mesh.crf` | AI meshes `.bin`, `.cal` skeletons, `.e`, textures | mixed |
| `motions.crf` | motions `.mc` (data) + `.mi` (info) | mixed |
| `snd.crf` | 4543 sounds, RIFF WAVE IMA ADPCM mono 22050 Hz | stored |
| `intrface.crf` | menus and HUD `.pcx`, `.str` strings, `.fon` fonts | mixed |
| `strings.crf`, `books.crf` | `.str` text, book pages; `german/` only (GOG) | mixed |
| `bitmap.crf`, `pal.crf`, `default.crf` | misc bitmaps, palettes | not checked |
| `editor.crf` | DromEd only | not needed |

Mixed: small or incompressible members are stored, the rest Deflate.

`snd.crf` is stored so the engine can stream from it; the port reads it
in place (no unpacking on the Mac). Open: `.bin` models, `.mc`/`.mi` motions, `.fon` fonts. `.str` strings: `str.md`.
