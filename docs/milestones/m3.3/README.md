# m3.3 — Training mission's objects drawn on the PowerBook (2026-11-08)

![thiefref software mode and the port on the PowerBook at nine test positions](thiefref-vs-powerbook.png)

Left of each pair: the original (OldDark 1.37 under Proton, software
renderer). Right: the port on the PowerBook. These positions are the
seven of m3.2 without the sky view, plus three with objects: trees,
the weapons table and the chandelier. The HUD is not drawn yet.

What draws the objects:

- **Objects** (`Dark/UnportedObjects.cpp`, a stand-in for the object
  system):
  - Reads `P$Position`, `P$ModelName`, `P$Scale`, `P$RenderTyp`,
    `P$SelfIllum` and `P$ExtraLigh` from `dark.gam` and `miss1.mis`.
  - Inherits through `L$MetaProp`: the object's own value first, then
    its donors by priority.
  - Leaves out objects that sit in an inventory (`L$Contains`), such
    as the player's compass.
  - Result: 89 of 233 positioned objects have a model.
- **Models** (`Dark/objmodel.cpp`):
  - `.bin` files (LGMD versions 3 and 4) from `res/obj.crf`, read
    field by field.
  - Textures are GIFs from `txt16\` or `txt\` (new
    `Tech/namedres/gif.cpp`). Those not in DARKPAL are remapped through
    the inverse palette.
- **Lighting and drawing** (`Dark/rendobj.cpp`):
  - Lighting as in `setup_object_lighting` and mlight: the mission's
    ambient (`RENDPARAMS`) and the cell's lights, with a radius test,
    the spotlight cone and a shadow ray through the portals
    (`Dark/wrcast.cpp`). The strongest lights are near lights, the rest
    go into the ambient.
  - The BSP nodes are drawn back to front (`render_node_b2f`), with
    subobject joints at rest.
  - Each object is drawn after the nearest visible cell its bounding
    sphere reaches, clipped to those cells' regions.
- **Polygons** (`Dark/portdraw.cpp` `portal_draw_model_poly`): Gouraud
  light through the palette's light table, perspective-correct texture,
  mip level per polygon.
- **Free camera** (`Dark/Unported.cpp`): the default Thief keys plus
  the mouse:
  - W/S or Up/Down: forward and back.
  - A/D: strafe.
  - Mouse: turn and look.
  - Space/C (or R/F): rise and fall.
  - PageUp/PageDown: look up and down; End levels the view.
  - Shift: run.
  - Escape: quit.
  - `tests/autotest/m3_input.txt` checks it.

Machine: PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2, build
`retro68/build-german-debug` (-O2), 640x480 16-bit. Command:

```sh
python3 tools/machw.py autotest tests/autotest/m3_3.txt --mission 1
```

Verified:

- **PowerBook**: `result=pass`, nine shots ([log](powerbook-m3_3.log)).
  - 71 objects drawn, 2670 polygons.
  - Load times: objects read in 314 ms, models in 669 ms.
  - With `bench 72` (one full turn), frame times with objects:

    | Position | Frame time | Rate | Without objects (m3.2) |
    |---|---|---|---|
    | Start room | 42 ms | 23.5 fps | 40 ms |
    | Archery yard | 48 ms | 20.4 fps | 44 ms |
    | Chandelier hall | 42 ms | 23.7 fps | — |
- **Against thiefref**: these match in place, shape, texture and
  brightness:
  - lanterns, torches, targets, training dummy, trees, table and
    weapons, chandelier and doors (closed, see below).
  - The objects in the shadow of the weapons table are as dark as in
    the reference.
- **Differences** (docs/todo.md):
  - The start room's door is open in the reference: a script opens it,
    and scripts are not run yet.
  - The guard in the cross room and other AI or mesh models are missing
    (`mguard`, `.bin` "LGMM" in `mesh.crf`).
  - No flame particles.
  - No shadows of objects on other objects.
  - Animated lights are at full brightness.
  - Objects are not split between cells.
  - The terrain colours are as in m3.2.
