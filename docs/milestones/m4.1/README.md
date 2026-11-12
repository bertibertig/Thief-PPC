# m4.1 — Training mission through lgd3d on RAVE (2026-11-12)

![OldDark 1.37 in Direct3D mode and the port's RAVE renderer on the PowerBook](thiefref-vs-powerbook.png)

Left: the original (OldDark 1.37 under Proton, Direct3D 6 through
wined3d, `THIEFREF_HW=1`). Right: the port on the PowerBook G3 Lombard
(ATI Rage LT Pro, "ATI 3DRage QD3D Rave Engine"), the pictures read back
from the engine's draw buffer. Views: `archery_yard`, `hall_east` and the
trees. The average colour of each pair is within 2 of 255 levels. The
reference shows its HUD; the port has none yet. The sky differs: the
original's Direct3D mode draws it differently from its software mode
(open, docs/todo.md Phase 4).

![Ten test positions on the PowerBook in RAVE mode](powerbook-ten-views.png)

The ten positions of m3.3 on the PowerBook in RAVE mode
(`tests/autotest/m4_1.txt`): world textures, lightmaps, sky box,
objects, the creature and the trees' transparent textures.

What draws it (docs/findings.md "lgd3d on RAVE"):

- `Tech/lgd3d/` — the hardware rasterizer library with the original's
  interface, on a RAVE draw context instead of `IDirect3DDevice3`:
  `d6Frame.cpp` (engine choice, draw context, frame, read back),
  `d6Sts_s.cpp` (z, blending, textures: opaque 8-bit bitmaps as CL8 with
  the palette slot's colour table, transparent ones as ARGB 1:5:5:5),
  `d6Prim_s.cpp` (fans of `r3s_point`s), `d6Intfc.cpp`.
- `Dark/porthw.cpp` — the lightmaps packed into 64x64 atlas textures.
- `Dark/ptdrawhw.cpp` — a cell's polygons with their textures, then
  their lightmaps multiplied over them (1.37's path without
  multi-texturing); sky box; model polygons lit through the vertices.
- `Platform/rave_host.c` — the host build's software RAVE engine with
  z-buffer, blending and palettized textures, for debugging on Linux.

Renderer and size are chosen by the original's config variables:
`game_hardware 1` takes RAVE (the software renderer stays the default
and the fallback), `game_screen_size` 640,480, 800,600 or 1024,768 in
either renderer.

Found on the PowerBook: the ATI engine queues triangles and applies a
changed blend mode at once, so triangles still queued are drawn with the
new mode (objects sent after a cell's lightmap pass came out multiplied
onto the wall behind them). `QAFlush` before every blend change fixes it.

Measured on the PowerBook (debug build, `bench`, one camera turn, frame
time without the sim):

| Place | 640x480 RAVE | 640x480 software (m3.3) |
|---|---|---|
| Start room | 33 ms (30.3 fps) | 42 ms |
| Archery yard | 34 ms (28.6 fps) | 48 ms |
| Chandelier hall | 32 ms (31.1 fps) | 42 ms |

| Start room | RAVE | software |
|---|---|---|
| 800x600 | 48 ms (20.5 fps) | 64 ms (15.5 fps) |
| 1024x768 | 75 ms (13.2 fps) | 98 ms (10.1 fps) |

(`tests/autotest/m4_sizes.txt`; the software numbers of this table are
from the same day's build.)

Not in this milestone: water in RAVE mode (m4.2), the HUD, pixel-exact comparison with Direct3D, a release build.
Emulators have no RAVE engine and stay in software.

- Machine: PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2, Rage LT Pro 8 MB.
- Build: `retro68/build-german-debug`, working tree on top of 87e95c0.
- Log: [powerbook-m4_1.log](powerbook-m4_1.log).
