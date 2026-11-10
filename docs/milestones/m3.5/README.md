# m3.5 — The player walks through the training mission on the PowerBook (2026-11-10)

![thiefref (software) and the port on the PowerBook: the start, the corner of the start room, and the walk down the hall to the cross room](thiefref-vs-powerbook.png)

Left: the original (OldDark 1.37 under Proton, software renderer).
Right: the port on the PowerBook (software renderer).

1. The start after landing: eye 5.60 above the floor in both (camera
   28.50 6.50 5.60, heading 208.1).
2. The corner of the start room after four 0.5 s presses of W (table
   below).
3. After walking west from `hall_east` down the steps towards the cross
   room. The reference stands at x −34.80: the cross room's door (object
   61, a rotating door) stops it there. The port stands at −27.21 after
   its 2.5 s walk; it would walk through the door, because objects are
   not in the physics yet.

The walk from the start into the corner of the start room (four steps
of 0.5 s with W) climbs a step, slides along the wall and stops in the
corner:

| | end position | eye |
|---|---|---|
| thiefref (three runs) | 13.45–13.46 −5.81–−5.82 | 5.60–5.61 |
| port, PowerBook | 13.79 −5.21 | 5.60 |
| port, host | 13.44 −5.80 | 5.60 |

The reference's sim runs faster than real time under Proton. Its frames
are shorter than the sim's 10 ms minimum, so it walks further per key
press. The PowerBook (about 50 ms frames) walks in real time and stops a
little short of the reference's point. The host build with the same
10 ms minimum ends 0.02 from the reference.

What moves the player:

- **Physics frame** (`Dark/phcore.cpp`): `PhysUpdate` in frames of at
  most 80 ms. Each frame does the controls, dynamics (gravity, friction
  from the contacts), constraints, model update, terrain collisions,
  resolution sorted by time (bounce, step-up `CheckStep`, contacts) and
  the move with a 0.01 backup.
- **Player model** (`physapi.cpp`, `phmod.cpp`): five submodels: head
  and body spheres of radius 1.2, knee, shin and foot points; mass 180.
  The head is on a spring. Eye 0.8 above the head (`phmoapi.cpp`).
  `PreventPlayerFall` stops a slow walk off a ledge.
- **Terrain tests** (`phmodsph.cpp`, `sphrcst.cpp`, `bspsphr.cpp`,
  `wrcast.cpp`): spheres through the spherecaster (polygons, edges,
  vertices), points as portal raycasts.
- **Controls** (`phctrl.cpp`, `plyrmode.cpp`): walk 5.5 per unit
  (W = 2: 11 per second), back 2.75, sideways 3.85, creep (Shift) half.
  The push towards the wanted speed is limited by the friction under the
  player.
- **Keyboard turning** (`headmove.c`): the turn keys set a wanted rate
  of 131.8° per second. The head speeds up to it and slows down from it
  (constants at 0x006A67E0). This is the mouse look's path, as in 1.37.
- **Sim time** (`Unported.cpp`, as `simtime.cpp`): each frame counts 10
  to 125 ms (0x006B16A0).

Machine: PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2, build
`retro68/build-german-debug` (-O2), 640x480 16-bit. Command:

```sh
python3 tools/machw.py autotest tests/autotest/m3_5.txt --mission 1
```

Verified:

- **PowerBook**: `result=pass`, three shots ([log](powerbook-m3_5.log)).
  - The player lands at the start and walks at 10.97 per second.
  - It climbs the step in the start room and slides into the corner.
  - Left turns by 72.5° in a 0.5 s press (with the glide) and Right
    turns back.
  - It walks down the steps of the west hall.
  - Frames take 47–66 ms while walking (average 49–51).
- **Host build**: the same script, also with `ppc_frame_ms=60`
  (PowerBook frame times).
- **Against thiefref**: start height, walking direction, the step-up and
  the corner. The reference was driven with `tools/thiefref.sh hold`
  and `where`. `where` now uses a key bound to `player_cam_save`,
  because the console no longer opens under Xvfb.
- **QEMU 9.2.2** (later, 2026-11-10): `m3_5.txt` passes (corner 13.46
  −5.56, hall −26.01, about 34 ms per frame).
- **Not run**: DingusPPC (its 64 MB are too little for Thief) and RAVE
  (m4).
- **Differences** (docs/todo.md):
  - No objects in the physics: doors, crates and creatures do not stop
    the player.
  - No head bob and no landing motions: the eye sways by about 0.25 in
    the reference while walking (done in m3.6).
  - No jumping, crouching, leaning, climbing or swimming yet (jumping,
    crouching and leaning in m3.6).
  - Terrain friction is the same for every texture.
  - Edges and vertices shared between cells are tested once per cell
    (the original merges them).
