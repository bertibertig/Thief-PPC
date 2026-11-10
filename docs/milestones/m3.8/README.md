# m3.8 — Water in the software renderer (2026-11-10)

![The game's own screen dumps and the port on the PowerBook: the pool from above and from inside](dump-vs-powerbook.png)

Left: the original's own `screen_dump` (OldDark 1.37 under Proton,
software renderer). Right: the port on the PowerBook (software renderer,
`tests/autotest/m3_8.txt`). Top: `pool_above`, looking along the
training mission's flowing pool. Bottom: `pool_under`, inside it,
looking up through the surface.

The streaks lie in different places because 1.37 moves the water
texture (cell motion), which the port does not do yet. The port has no
HUD yet.

What was found (docs/findings.md "Water in the software renderer"):

- The software modes take the `waterhw` textures from the `water`
  family. Those are 65 % index 0, and an 8-bit image with an index 0
  is transparent (`BMF_TRANS`). The transparent mapper leaves those
  texels out and draws the rest without a clut.
- Media: a cell reached through a water surface inherits a chain of
  colour lookup tables. A water cell is drawn through the haze row 196
  (half-way to RGB 40, 50, 10), and so is everything seen from inside
  the water.

What was added:

- `Dark/pt_clut.cpp`: `pt_get_clut` and its cache.
- `portal.cpp`: the clut chain in `add_region`.
- `portdraw.cpp`: the cell's clut in `draw_region`, transparent
  spans, `compute_water_clut`.
- `render.cpp`: the clut list and the medium cluts.
- `portsurf.cpp`: a clut becomes 16-bit tables once, and surfaces are
  built through them, so the haze costs nothing per pixel.
- `texmem.cpp`: the `water` family, `BMF_TRANS`, a single mip level for
  transparent textures.

Verified:

- **PowerBook** (`m3_8.txt`, `result=pass`, log `powerbook-m3_8.log`):
  a camera turn in the pool averages 47 ms per frame (20.9 fps). The
  start room against its dump is 3.93, as before.
- **Mean colour against the dumps** (RGB):

  | area | dump | PowerBook |
  |---|---|---|
  | pool from above (surface and floor) | 34.9 35.4 26.5 | 35.5 34.0 28.2 |
  | from inside: the pool's floor | 29.0 29.1 14.8 | 30.2 26.5 15.3 |
  | from inside: the walls above the water | 32.4 34.3 23.7 | 32.7 31.6 24.4 |

- **Not run**: QEMU, DingusPPC (too little RAM), RAVE (m4).

Open (docs/todo.md):

- The flowing texture (`portal_cell_motion`, `FLOW_TEX`, `CELL_MOTION`).
- `FlowColor`, `WATERBANKS` and `WaterColor` are not read. In the
  training mission they all give the default colour.
