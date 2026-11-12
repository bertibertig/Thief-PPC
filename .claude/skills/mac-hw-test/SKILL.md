---
name: mac-hw-test
description: Deploy and run a Thief PPC build or test app on the real PowerBook G3 Lombard (Mac OS 9.2.2, ATI Rage LT Pro) through tools/machw.py and the classic-mac-hardware MCP (machine powerbook-g3-thief), fetch logs, screenshots and profiler CSVs. Use for every acceptance test, every RAVE renderer test and every performance measurement; emulators never replace this step.
---

# Real-hardware test on the PowerBook G3

Machine id: `powerbook-g3-thief` (config
`~/.config/classic-mac-hardware/machines.json`, outside the repo; it holds
the Mac's LAN address and the FTP login). Same PowerBook as Siedler's
`powerbook-g3-s4`, JA2's and Mana's, but RumpusFTP user `macthief` with
its own root folder, which holds its own LaunchAPPLServer. Only one
LaunchAPPLServer can listen on port 1984 at a time: the Thief one must be
running. Never use the other ports' machine ids for Thief tests.

## 0. Is the Mac up?

```sh
python3 tools/machw.py call test_connection '{"machine":"powerbook-g3-thief","test_launchappl":true}'
```

If it fails, stop and ask the user to switch the PowerBook on with
RumpusFTP and the Thief LaunchAPPLServer running. No emulator fallback for
acceptance or RAVE.

## Test apps (works now)

```sh
python3 tools/machw.py run retro68/build-raveprobe/ThiefRaveProbe.bin \
  --fetch ThiefRave.log ThiefRave.ppm --out .hw-out/raveprobe
```

Runs the app through LaunchAPPL (stays connected until it quits, no 45 s
limit), then downloads the named files from the FTP root; `.ppm`/`.bmp`
are converted to PNG. Delete stale outputs on the Mac first when a run
might not write them (`machw.py call delete_files '{...}'`). Read the
log and the PNG before reporting.

## The game: scripted autotest (Phase 1+)

The game root on the Mac holds `res/` and the port's config files
(Phase 2): write them with `tools/port_cfg.sh DIR` (OldDark install.cfg
and cam.cfg, user.cfg, the user's dark.cfg) and upload each to `/` with
`upload_file`. Never upload NewDark's `patches/` or the GOG install.cfg.

```sh
python3 tools/machw.py autotest tests/autotest/smoke.txt \
  --build retro68/build-german-debug [--capture 75]
```

Uploads the script and an `options.cfg` naming it, clears old logs, runs
`ThiefPPC.bin`, downloads `ThiefPPC-Debug.log`, `THIEFAUTOTEST.log`,
`THIEFPROF.csv`, `THIEFTRACE.txt` and every screenshot into `.hw-out/`,
restores the normal `options.cfg`. Exit code 0 only on `result=pass`.
The script runner comes with the platform layer from Siedler4-PPC
(`s4_autotest.c` → `thief_autotest.c`); keep scripts in `tests/autotest/`.

Straight into a mission at a test position (port's test hooks,
`Dark/PortDebug.h`; positions from `tests/locations/`): `--mission 1
--at big_hall` sets `command_line=ppc_mission=1 ppc_location=...`;
scripts can use `goto x,y,z,h,p,b`, `where` and `bench N` (one camera
turn in N frames, average frame time in the log). The mission files
(`miss1.mis`) must be in the Mac's game root, `fam.crf`, `pal.crf`,
`obj.crf` and `mesh.crf` in `res/` (uploaded 2026-11-08, `mesh.crf`
2026-11-10). The key bindings need `default.bnd` and `user.bnd` in the game root (uploaded 2026-11-12); without them every key is dead. The mission loop reads the mission flags from `res/strings.crf` (uploaded 2026-11-12). Since m3.13 the panels run between the loop's states, so the game-mode scripts start with `tick 1` (wait for the first frame of sim time) before their first `wait`.

Comparison with the original: the same state in `thiefref` (software for
the software path, `THIEFREF_HW=1` for RAVE), then
`tools/compare_screens.py WIN.png MAC.png OUT` (to be copied from
Siedler4-PPC with the platform layer).

## MCP tools directly

`list_directory`, `upload_file`, `download_file`, `delete_files`,
`execute_binary` (only for runs under 45 s: the MCP kills its client then
and port 1984 stays closed for minutes). `machw.py call TOOL '{json}'`
issues the same calls from the shell.

## Screen capture

Cam Link: find the node with `v4l2-ctl --list-devices`, make sure it is
free (`fuser -v /dev/video0`, never kill another holder), record with
`--capture SECONDS` or ffmpeg in the background.

## Renderers

Software and RAVE (docs/plan.md "Renderers"). The PowerBook is the only
place where RAVE is tested and measured. Run each acceptance scene in both
modes and name the mode in every report and screenshot file name.

## Report

State what was verified on hardware and what was not. A feature counts as
working only when the log and the pictures both confirm it.

RAVE runs (since m4.1): `--hardware` adds `game_hardware=1`,
`--game-size 800,600` sets `game_screen_size`; shots are read back from
the engine's draw buffer. Script commands for diagnosis: `hwdebug N`
(`Dark/portal.h`). Example: `tools/machw.py autotest
tests/autotest/m4_1.txt --mission 1 --hardware --out .hw-out/m4_1`.

## Status (2026-11-07)

`run` verified with the RAVE probe (m0.3). `autotest` waits for the game
build with its script runner.
