# m0.4 — The training mission's world, read from the original data (2026-11-07)

![Reference and viewer side by side](wrview-training-side.png)

Left: OldDark 1.37 software renderer (thiefref, m0.2). Right:
`tools/wrview.py` on the host, drawing only what `miss1.mis` and
`fam.crf` contain, from the mission's start point (object 5 via the
`L$PlayerFac` link, `P$Position` 28.5/6.5/6.0, heading 208°), 90° field of
view:

- world rep chunk `WR` v0.23 (`re/formats/wr.md`): 1104 cells, 11,759
  polygons (6067 drawn, 5700 portals), BSP, light tables; the reader ends
  byte-exact at the chunk end in all 17 missions;
- textures through `TXLIST` (`re/formats/txlist.md`) from the family
  folders of `fam.crf` (8-bit PCX with their palettes);
- texture and lightmap coordinates as computed by `draw_surface_*`
  (`ptdrawhw.c`), static lightmaps plus the torches' animated maps.

Not drawn: objects (the keyhole door, torches, flames), sky, water, the
HUD. The viewer is a format check, not the port's renderer: it maps every
pixel through the plane equation in Python/numpy (about one second per
frame) with point-sampled textures and bilinear lightmaps.

![Plan of the training mission](wrview-training-plan.png)

Plan view of the floor polygons (brightness = mean lightmap, colour =
height); the red circle is the start point, bottom right.

How it was made:

```sh
. tools/local-env.sh
python3 tools/wrread.py game_data/miss1.mis
python3 tools/wrview.py game_data/miss1.mis docs/milestones/m0.4/wrview-training-start.png \
    --plan docs/milestones/m0.4/wrview-training-plan.png
```

Verified: on the host against the thiefref screenshot only (no Mac code in
this milestone). Mean absolute difference over the picture without HUD:
11.4 grey levels (the missing objects, filtering and the software
renderer's light tables are not separated yet).
