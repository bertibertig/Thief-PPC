# m3.9 — Flowing water: cell motion (2026-11-11)

![OldDark 1.37 and the port on the PowerBook at the same phase of the flow](ref-vs-powerbook.png)

Left: OldDark 1.37 under Proton (software renderer, screen grabs, so
brighter than the game's own dumps). Right: the port on the PowerBook
(software renderer, `tests/autotest/m3_9.txt`). Each reference grab
was picked as the one that best matches the PowerBook's shot. Top:
`pool_above`, the training mission's pool, whose texture slides 1 unit
per second towards the camera (motion 1). Bottom: `pool_turn`, looking
down on the patch south of the pool, whose texture turns 5° per second
(motion 2).

![Three PowerBook shots of the pool, one after the other](powerbook-pool-flow.png)

The pool on the PowerBook in three shots taken 1.36 s apart: the streaks
move towards the camera.

What was found (docs/findings.md "Flowing water: cell motion"):

- The `CELL_MOTION` chunk after `WR` holds the moving water's centres
  and angles. It also holds how much each one changes per second.
- `MedMoUpdateCellMotion` advances them every sim frame.
- `portal_position_portal_texture` lays the water texture out from the
  centre and the angle instead of the polygon's own axes: 4 units per
  64 texels, projected into the surface along the major axis.
- 1.37's sim clock counts at least 10 ms per frame. Under Proton it
  draws faster than 100 fps, so its water flows about 2.4 times faster
  than the wall clock there. On the PowerBook the frames are longer
  than that, and the sim runs in real time.

What was added:

- `Dark/wrloop.cpp`: the chunk is read and reset.
- `Dark/medmotn.cpp`: the motion per sim frame, called from the frame
  loop before the animated lights.
- `Dark/portwatr.cpp`: the texture axes.
- `Dark/portdraw.cpp`: `draw_region` takes the motion path for moving
  polygons.

Verified:

- **Host against 1.37**: every reference grab matches a port frame of
  known sim time with correlation 0.91–0.96 (pool and turning patch).
  The phases of grabs taken over 1–5 s advance at 2.3–2.4 times the
  wall clock, which is the frame clamp's rate.
- **PowerBook** (`m3_9.txt`, `result=pass`, log `powerbook-m3_9.log`):
  - the shots match the host's frames at 0.97–0.99;
  - the pool advances 1.2 s of sim time per shot, and the turning patch
    2.1 s between its two shots;
  - a camera turn over the pool averages 34 ms per frame (28.7 fps).
- **Not run**: QEMU, DingusPPC (too little RAM), RAVE (m4).

Open (docs/todo.md):

- `FlowColor` (the haze of a moving medium), `WATERBANKS` and
  `WaterColor` are not read. In the training mission they all give the
  default colour.
