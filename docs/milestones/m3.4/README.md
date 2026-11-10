# m3.4 — Training mission's creatures drawn and animated on the PowerBook (2026-11-10)

![thiefref in Direct3D mode and the port on the PowerBook at four test positions](thiefref-vs-powerbook.png)

Left of each pair: the original (OldDark 1.37 under Proton, Direct3D 6
renderer). Right: the port on the PowerBook (software renderer). The
positions are:

1. the cross room;
2. the keeper in the cross room, close;
3. the guard in the library corridor;
4. the rope in the archery yard (the thin line between the pillars).

The reference's player start is the test position lowered to eye
height, so its views sit a little lower. The HUD is not drawn yet.

What draws the creatures:

- **Meshes** (`Dark/objmodel.cpp`): "LGMM" meshes from `res/mesh.crf`
  (format in `re/formats/mm.md`) with their GIF textures. The training
  mission uses `expkeep` (three keepers), `mguard` (the guard; its sword
  is part of the mesh) and `rope` (two ropes).
- **Poses** (`Dark/UnportedCreatures.cpp`, a stand-in for the creature
  system):
  - Reads `CRET_SYSTEM`: each creature's torso and limb records and its
    multiped. All are saved in the rest pose.
  - Computes the joints as `mp_read_multiped` and `MoveButt` do.
- **Motions** (`Dark/motdb.cpp`, `motset.cpp`, `motschem.cpp`, the tag
  database files; format in `re/formats/motion.md`):
  - `motiondb.bin` gives the humanoids' idle schema (tag `Stand`) with
    three motions.
  - As the motor's maneuvers do, each run takes a random one of them
    (`GetRandomMotion`). It plays from the capture data in
    `res/motions.crf` and is followed by the next random pick.
  - Each motion starts from where the last one left the creature and
    blends in over 500 ms, as `mp_update` does. Two of the three motions
    are turns of about 112° (added after the milestone, 2026-11-10).
- **Drawing** (`Dark/rendobj.cpp`):
  - Rigid and stretchy segments (`mm_transform_seg_any`).
  - Lit per vertex like the object models.
  - Triangles sorted by depth (`mm_polysort_global`).
  - A creature in view is posed again every frame.

Machine: PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2, build
`retro68/build-german-debug` (-O2), 640x480 16-bit. Command:

```sh
python3 tools/machw.py autotest tests/autotest/m3_4.txt --mission 1
```

The Mac needs `motiondb.bin` at the game root and `res/mesh.crf` and
`res/motions.crf`.

Verified:

- **PowerBook**: `result=pass`, four shots ([log](powerbook-m3_4.log)).
  - Six creatures posed: four humanoids with idle motions, two ropes.
  - With `bench 72` (one full turn at the keeper): 53 ms per frame
    (18.8 fps). Before the motions this was 52 ms.
- **Host build**: the guard's pose changes between frames.
- **Against thiefref (Direct3D)**: these match in place, shape, pose,
  texture and lighting:
  - the keepers standing with their arms down;
  - the guard with his purple tabard and the sword in his right hand;
  - the ropes.
- **The reference's software renderer** draws mesh textures with their
  colour indices through `DARKPAL` instead of the GIF's own palette:
  speckled colours, a blue tabard with a yellow pattern and a blue
  sword. Direct3D mode and the port use the GIF's colours; the port
  keeps them.

  ![the guard in the reference's software and Direct3D renderers](thiefref-software-vs-d3d.png)

  One software-mode shot showed the keeper with raised arms. Later shots
  show it with its arms down: one of the three idle motions had been
  caught.
- **Differences** (docs/todo.md):
  - The idle motions are the only AI behaviour. Walking, turning and
    reacting to the player come with the AI.
  - The random sequence differs from the original's (seeded by the
    clock there, fixed in the port).
  - Version 2 mesh materials (alpha, self-illumination) are not read.
    The training mission has none.
