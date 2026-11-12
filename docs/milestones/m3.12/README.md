# m3.12 — The game mode through the reconstructed loop (2026-11-12)

![The start room on the PowerBook, before and after: standing, then crouched](powerbook-before-after.png)

The port's training mission on the PowerBook G3 in the software renderer
(`tests/autotest/m3_11.txt`). Top: the m3.11 build, whose game mode was
a stand-in loop in `Unported.cpp`. Bottom: this build, where the game
mode runs through `ILoop::Go` with 1.37's loop modes and clients. The
pictures are the same; nothing visible was supposed to change.

What was added (critical path step 2.2a):

- The loop modes: `basemode`, `gamemode` (with `game_script` and
  `game_always_script` on the first frame), `loopapp`, and Dark's own
  client modes (`drkinit`, `drkloop`). They use 1.37's lists. Clients
  that are not reconstructed yet are skipped by the dispatcher.
- The simulation: `simstate`, `simtime` (sim clock and the `SIM_TIME`
  block), `simman` (`IID_ISimManager`, the `SIM_MAN` block, the
  start/suspend/stop rules), `simloop`.
- The game mode's clients: physics, player, render, screen manager, UI,
  Dark Sim (`headmoveCheck`), Dark Render. They run in 1.37's order from
  the constraints. `CoreEngineAppInit` sends `kMsgAppInit` to all of
  them.
- `Dark/UnportedGame.cpp`: stand-ins for the screen manager, the camera,
  `cam_render_scene` and the game shell, until `scrnman`, `camera.c`
  and `wgshell` are reconstructed.

Checked on the PowerBook:

- `m3_11.txt`: the camera `where` after each step matches the m3.11 run
  (walk to 16.45 0.06, look up -30°, lookcenter, mouse turn, crouch eye
  3.59, creep).
- `m3_3.txt`: all ten positions pass. Benches: 34, 40 and 35 ms per
  frame, as before.
- `m4_3.txt`: software → RAVE → software → Ctrl+Option+R → toggle.
  Each picture matches the earlier one of the same renderer pixel for
  pixel. Benches: 34 ms software, 32 ms RAVE.

Not changed and not checked against thiefref again. The end states were
compared in m3.11.

- Machine: PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2.
- Build: `retro68/build-german-debug`, working tree on top of f3f63cb.
- Logs: [powerbook-m3_11.log](powerbook-m3_11.log),
  [powerbook-m4_3.log](powerbook-m4_3.log).
