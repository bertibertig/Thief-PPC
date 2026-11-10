# m3.7 — Renderer colours as 1.37's 8-bit game mode (2026-11-10)

![The game's own screen dumps and the port on the PowerBook: start room, hall east, archery yard, wood room](dump-vs-powerbook.png)

Left: the original's own `screen_dump` (OldDark 1.37 under Proton,
software renderer; `l` in `tools/thiefref.sh`). Right: the port on the
PowerBook (software renderer, `tests/autotest/m3_2.txt`). The
differences in content are open items, not colours. The port has no
HUD yet, the start room's door is still closed in the port, and the
torch flames (particles) are missing.

What was found (docs/findings.md "Software game mode: 8 bits through
DARKPAL"):

- OldDark 1.37 runs its software game mode in **8 bits** through
  `DARKPAL`, even with `game_screen_depth 16`. Every texel is a `DARKPAL`
  index, whatever palette its family has.
- Wine converts that 8-bit screen with its own colours. This is why
  thiefref's screenshots never matched (mean difference 14–41 per
  pixel in m3.2). The game's own `screen_dump` is the true picture.
- Light, water and translucency are rows of one 256 x 256 table of
  palette indices. `compute_color_mix` builds it through the inverse
  palette.

What was added:

- **Inverse palette** (`Tech/dev2d/ipal.c`): Spencer Thomas's
  incremental inverse colour map, as 1.37 has it, including where it
  is not exact.
- **Colour tables** (`Dark/render.cpp`, `Dark/h2ocolor.cpp`):
  `compute_color_mix`, `build_tluc_table` with the light, bright and
  water rows, and `init_color_tables`.
- **Port renderer** (`portsurf.cpp`, `portdraw.cpp`, `texmem.cpp`): the
  light rows are turned into `DARKPAL`'s 16-bit colours, each component
  rounded to the nearest level. Unlit polygons use `DARKPAL` itself.
  Mip levels are averaged in `DARKPAL`.

Verified:

- **Tables against the running reference** (read with winedbg): the
  inverse palette and all 65536 entries of the table are equal byte
  for byte.
- **PowerBook** (`m3_2.txt`, `result=pass`, log
  `powerbook-m3_7.log`): the tables take 39 ms. Frames take 42 and
  48 ms, as before.
- **Pictures against the dumps** (above the HUD; "16-bit limit" is the
  dump itself in RGB555):

  | view | port vs dump | 16-bit limit | port vs dump in RGB555, within 1 level |
  |---|---|---|---|
  | start_room | 4.0 | 2.8 | 87 % |
  | hall_east | 2.8 | 2.2 | 86 % |
  | cross_room | 3.8 | 3.3 | 94 % |
  | big_hall | 3.6 | 3.5 | 99 % |
  | archery_yard | 3.4 | 2.3 | 84 % |
  | sky_view | 3.0 | 2.1 | 31 % (cloud detail) |
  | wood_room | 2.7 | 1.9 | 84 % |

  Before m3.7 the port's start view differed from the dump by 6.2 on
  the host. The port's floor was orange through the family palette.

- **Not run**: QEMU, DingusPPC (too little RAM), RAVE (m4).

Differences (docs/todo.md):

- The port's screen stays 16-bit. `DARKPAL`'s darkest entries have no
  RGB555 value, so dark scenes are up to 3 levels darker than the dump.
  An 8-bit Mac screen is a polish item.
- Objects and creatures: since the follow-up commit the port shows
  their texels as `DARKPAL` indices without a remap, as 8-bit mode does
  (the reference's speckled guard); their lighting is not checked
  against 1.37's 8-bit mappers yet.
- The water and haze cluts are built but not drawn yet.
