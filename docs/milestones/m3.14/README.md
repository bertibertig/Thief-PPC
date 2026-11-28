# m3.14 — The player object, its position and its camera (2026-11-28)

![On the PowerBook: the game mode at the player start, the camera on the player object](powerbook-player-start.png)

The training mission on the PowerBook G3 in the software renderer
(`tests/autotest/m3_11.txt`, `--mission 1`). The picture looks the same
as in m3.11–m3.13. Underneath, the player is now 1.37's player object,
made from the start marker, and the renderer looks through the player's
camera.

What was added (critical path step 2.2.3, first part):

- `Dark/objpos.cpp`: the `Position` property (`cPosProp` with its own
  store and data ops, saved field by field without cell and hint),
  `ObjPosGet`/`Update`/`CopyUpdate`/`SetLocation`/`Rotate`/`Translate`,
  the changed-object list and `ObjPosSynchronize` with the position
  listeners, `ObjDeleteAllRefs`/`ObjBuildAllRefs`. The object loop
  client inits it, syncs it each frame and rebuilds the references after
  a load.
- `Dark/plyrloop.cpp`: `PlayerCreate` from the player factory (the
  object with the `PlayerFactory` link: an object of the link's
  archetype, named "Player", at the factory's position),
  `PlayerDestroy`, `PlayerPosition`, the create and factory hooks, and
  the loop client with the player's camera (`gPlayerCam`) following the
  player each frame.
- `Dark/camera.c`: the camera (`CameraInit`, attach/detach, location,
  angle offsets, `CameraUpdate` with the modes; `user_camera_offset`).
- `Dark/drkgame.cpp`: Dark's player hooks. The create hook gives the
  player its physics, and the factory hook finds the `PlayerFactory`
  link.
- Physics: `physapi.h` (the part the camera and the player use). The
  player model's moves update the player object's position.
- The renderer's stand-in camera (`UnportedCameraFrame`) now reads
  `gPlayerCam`. A goto or the start places the player object and its
  physics.
- Port fix: an autotest `goto` that came in while the free camera was
  moving (`GetAsyncKeyState` pumps the events) was overwritten by the old
  camera. It now wins. Before this fix, m3_3's third bench sometimes
  measured the second position again.

Checked on the PowerBook (runs 20261128-101745 … -102931):

- `m3_11.txt`: walk, turn, look up, lookcenter, mouse look, crouch (eye
  5.61 → 3.59) and creep, all as in m3.11. The positions after the
  timed key holds vary by one or two frames from run to run, the same
  spread as between earlier runs.
- `m3_12.txt`: main menu → briefing → game; W walks.
- `m3_3.txt`: the ten pictures are identical to m3.13's, apart from
  animation noise (creatures, water; at most 466 pixels). Benches: 34, 40
  and 35 ms, as before.
- `m4_3.txt`: all five pictures are identical, pixel for pixel. Benches:
  34 ms in software and 32 ms in RAVE.

Not done yet in 2.2.3: the real game shell, `scrnman`/`scrnmode`, the
campaign, the checkpoint and the sim menu. Also open: the player's arm
(`PlayerCbllm`), the `player_model` config, and moving the factory's
contents to the player.
