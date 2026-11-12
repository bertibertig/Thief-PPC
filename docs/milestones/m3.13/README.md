# m3.13 — The game through the startup chain and mission loop (2026-11-12)

![On the PowerBook: main menu, briefing, then the game mode](powerbook-mission-loop.png)

The port's game on the PowerBook G3 in the software renderer, started
without test hooks (`tests/autotest/m3_12.txt`):

1. The main menu.
2. "Neues Spiel" → "Training Anfangen", then the briefing B01 (skipped
   with Space after 5 s).
3. The game mode at the player start, after the loading screen's
   database load and the mission's preparation.

Before this milestone, a hand-written sequence in `WinMain` did these
steps. Now 1.37's own structure does them: the startup chain builds the
application, and the mission loop's mode runs under every other mode,
pushing one mode per step.

What was added (critical path step 2.2b):

- `Tech/entrywin/entrywin.cpp` (`WinMain`), `Tech/appcore/appcore.cpp`
  (`_AppMain`, `AppOnExit` with `AppExit`), `Dark/initedit.cpp`
  (`AppCreateObjects`, `AppInit`, `AppExit` without DromEd's editor),
  `Dark/main.cpp` (`AppMain`: `ILoop::Go` on the primordial mode).
- `Dark/drkmislp.cpp`: the mission loop. It has all 18 functions, the
  `MISSLOOP` campaign file variable, the state table, the mission flags
  and the next mission from `missflag`, and the `mission_loop` command.
- `Dark/gameapp.cpp`: "Game system init", whose init starts the command
  system.
- `Dark/UnportedPanels.cpp`: one stand-in panel mode for the main menu
  with the New Game screen, the loading screen, the movies, the book
  mode, the loadout, the debriefing and the metagame. Each returns to the
  mission loop as 1.37's panel does. `PlayerCreate` (plyrloop) builds the
  stand-in objects after the difficulty's preparation.
- Platform: the shutdown runs as an atexit handler after the game's
  `AppOnExit`.

Checked on the PowerBook:

- `m3_12.txt`: main menu, New Game, briefing, then the loading (6.5 s
  database load), the preparation and the game mode at the start; W
  walks. Escape ends the game, and `AppExit` stops the sim on the way
  out.
- `m3_11.txt`: the same camera positions as in m3.12.
- `m4_3.txt`: every picture is identical to m3.12's, pixel for pixel.
- `m3_3.txt`: the pictures are identical except for creature animation
  noise (at most 195 pixels). Benches: 34, 40 and 35 ms.

Not compared with thiefref: the order of the states is 1.37's by
construction, and the screens are the earlier milestones' stand-ins.

- Machine: PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2.
- Build: `retro68/build-german-debug`, working tree on top of 201c9b8.
- The Mac's `res/` now holds `strings.crf` (uploaded 2026-11-12).
- Log: [powerbook-m3_12.log](powerbook-m3_12.log).
