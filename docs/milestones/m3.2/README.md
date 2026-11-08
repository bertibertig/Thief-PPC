# m3.2 — Training mission drawn by the software portal renderer on the PowerBook (2026-11-08)

![thiefref software mode and the port on the PowerBook at the seven test positions](thiefref-vs-powerbook.png)

Left of each pair: the original (OldDark 1.37 under Proton, software
renderer). Right: the port on the PowerBook. Objects (torches, lantern,
targets, items) and the HUD are not drawn yet; they come with the object
renderer and the game's UI.

What draws the world:

- **Textures** (`Dark/texmem.cpp`): the mission's `TXLIST` names each
  texture's family and file; the PCX files come from `res/fam.crf`, each
  drawn with its family's `full` palette (`grs_bitmap.align` is the
  palette slot, as `grd_ltab816_list[texture->align]` in the original).
  The `FAMILY` chunk names the sky (`nsky`), whose faces load as well.
  74 of 75 textures load (`null` has no file, as in the original).
- **Traversal** (`Dark/portal.cpp`): from the camera's cell through the
  portals that face the camera, regions as octagons, the original's
  topological sort (`select_next_region`), drawn back to front.
- **Polygons** (`Dark/portdraw.cpp`): clipped to the near plane and the
  cell's region, mip level as in `compute_mip`, texture mapping as in
  `compute_tmapping` (anchor, `u_base`/`v_base`, lightmap base), the
  port's own perspective mapper (divide every 16 pixels). The sky is the
  original's background cube (texture ids 250–255, faces t/b/e/n/w/s).
- **Lit surfaces** (`Dark/portsurf.cpp`): texture × lightmap built once
  per polygon and mip level and cached. In 16 bits, light row = lightmap
  value / 16 (bilinear inside each lightmap texel), from 16-row light
  tables per palette. This is checked in DromEd 1.37 (`get_cached_surface`
  0x00547550, `pt16_surfbuild_*`, `palmgr_update_pal_slot`).
- **Game mode** (`Dark/Unported.cpp`): it draws every frame from the test
  camera. Keys: arrows to walk and turn, R/F to rise and fall,
  PageUp/PageDown to look, Shift to run, Escape to quit. `goto` moves the
  camera, and the new script command `bench N` makes one full turn in N
  frames and logs the average time.

Machine: PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2, build
`retro68/build-german-debug` (-O2), 640x480 16-bit:

```sh
python3 tools/machw.py autotest tests/autotest/m3_2.txt --mission 1
```

Verified:

- **PowerBook**: `result=pass`, all seven test positions drawn
  ([log](powerbook-m3_2.log)). With `bench 72` (one full turn):
  - Start room: 40 ms per frame (24.8 fps), 34 cells and 73 polygons on
    average.
  - Archery yard: 44 ms per frame (22.4 fps), 27 cells and 103 polygons.
  - A first view with no cached surfaces: 60–98 ms.
  - Textures load in 1.3 s, most of it building the inverse palettes for
    the mip levels.
- **PowerBook against the host build** (`tools/host_run.sh`, same
  script): the same picture at 5 bits per channel (0.00–0.22 % of the
  pixels differ, from floating point).
- **Against thiefref**: geometry, field of view, texture placement, mip
  levels, lightmaps and the sky match. Colours do not match exactly:
  - Mean difference per pixel is 14–41 (sum of R+G+B on 0–255), lowest
    in the dark rooms, highest in the wood room.
  - The reference's in-game pictures have channel values that a 16-bit
    screen cannot produce. Its light tables or present path differ from
    the plain `gr_compute_ltab816` rows, which is still open
    (docs/findings.md).
  - The wood room is warmer in the port than in the reference.
