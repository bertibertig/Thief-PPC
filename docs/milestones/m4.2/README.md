# m4.2 — Water in the RAVE renderer (2026-11-12)

![OldDark 1.37 in Direct3D mode and the port's RAVE renderer on the PowerBook at the pool](thiefref-vs-powerbook.png)

Left: the original (OldDark 1.37 under Proton, Direct3D 6,
`THIEFREF_HW=1`). Right: the port on the PowerBook G3 Lombard in RAVE
mode (`tests/autotest/m4_2.txt`). Top: `pool_above`, the water surface
over the pool's floor. Middle: `pool_under`, the world seen from inside
the pool. Bottom: `pool_turn`, looking down on the turning patch. The
average colours of each pair are within 4 of 255 levels (HUD rows left
out). The two sides are not at the same phase of the flow.

What was found (docs/findings.md "Water in hardware"):

- The mission's water polygons name textures of the family `waterhw`:
  opaque textures made for Direct3D. The software modes take the same
  names from `water` (transparent textures), which is all the port
  loaded so far.
- `portal_setup_water_hack` builds an ARGB 4:4:4:4 palette per water
  texture from its palette and the water's alpha (0.35, as 5/15); the
  surface is drawn blended through it.
- With the camera in water, `cam_render_scene` blends the whole picture
  with the water colour (40, 50, 10) at that alpha, in hardware mode
  only. The software modes haze through cluts instead.

What was added:

- `Dark/texmem.cpp`: the `waterhw` version of each water texture next to
  the software one (`TexmemGetHw`, `TexmemIsWater`).
- `Tech/lgd3d/d6Sts_s.cpp`: `lgd3d_set_alpha_pal`; an 8-bit texture set
  while blending becomes ARGB 4:4:4:4 through the alpha palette.
- `Dark/ptdrawhw.cpp`: the water setup, the queue of a cell's water
  surfaces (drawn after the cell's objects, z compare on) and the tint
  over the picture.
- `Platform/rave_host.c`: ARGB 4:4:4:4 textures in the host's engine.

Measured on the PowerBook (debug build, one camera turn, 640x480 RAVE):
28 ms per frame above the pool, 41 ms inside it (software, m3.8/m3.9:
34 ms above, 47 ms inside).

Not in this milestone: the animation frames of the `waterhw` textures
(`BLIN_1`…`BLIN_13`), the `WaterColor` property per flow group, the flash
bomb and fade that 1.37 mixes into the same tint.

- Machine: PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2, Rage LT Pro 8 MB.
- Build: `retro68/build-german-debug`, working tree on top of 87e95c0.
- Software mode checked again on the PowerBook with
  `tests/autotest/m3_8.txt` (pass, the pool as in m3.8).
- Log: [powerbook-m4_2.log](powerbook-m4_2.log).
