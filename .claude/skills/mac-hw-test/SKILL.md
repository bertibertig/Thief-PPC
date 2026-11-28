---
name: mac-hw-test
description: Deploy and run a Thief PPC build or test app on the real PowerBook G3 Lombard (Mac OS 9.2.2, ATI Rage LT Pro) through tools/machw.py and macdbg (MacDbgAgent on the Mac, macdbg project `thief`, target powerbook-g3-thief), fetch logs, screenshots and profiler CSVs. Use for every acceptance test, every RAVE renderer test and every performance measurement; emulators never replace this step.
---

# Real-hardware test on the PowerBook G3

macdbg project `thief` (target `powerbook-g3-thief`, app `ThiefPPC`, Mac
folder `/Powerbook G3 OS922/Coding/ThiefMac`). Config
`~/.config/macdbg/targets.json`, outside the repo; `python3 -m macdbg
projects` shows it. The Mac runs MacDbgAgent as a Startup Item (FTP on port
2121, LaunchAPPL-compatible listener on 1984); it puts every upload and
launch into the project's folder. Same PowerBook as the other ports; never
use their projects (`ja2`, `mana`, `s4`, `ra2`) for Thief tests. Setup and
troubleshooting: `MAC_HARDWARE.md`.

macdbg commands below: MCP tools of the same name, or from the shell
`PYTHONPATH=~/Coding/macppc-debug-interface python3 -m macdbg CMD`, or
`python3 tools/machw.py call CMD '{json}'` (project and target filled in).

## 0. Is the Mac up?

```sh
python3 tools/machw.py call status '{}'
```

If the agent does not answer, stop and ask the user to switch the
PowerBook on (MacDbgAgent starts with it). No emulator fallback for
acceptance or RAVE.

## Test apps (works now)

```sh
python3 tools/machw.py run retro68/build-raveprobe/ThiefRaveProbe.bin \
  --fetch ThiefRave.log ThiefRave.ppm --out .hw-out/raveprobe
```

Uploads the app into the Thief folder, launches it through the agent,
waits until it quits (no time limit), then downloads the named files from
the Thief folder; old copies of them are deleted first. Read the log and
the picture before reporting.

## The game: scripted autotest (Phase 1+)

The game root on the Mac (the Thief folder) holds `res/` and the port's
config files (Phase 2): write them with `tools/port_cfg.sh DIR` (OldDark
install.cfg and cam.cfg, user.cfg, the user's dark.cfg) and upload each
with `put` (`{"local":"DIR/user.cfg","remote":"/Powerbook G3
OS922/Coding/ThiefMac/"}`). Never upload NewDark's `patches/` or the GOG
install.cfg.

```sh
python3 tools/machw.py autotest tests/autotest/smoke.txt \
  --build retro68/build-german-debug [--capture 75]
```

macdbg's `project_autotest` with the port's options: uploads the script
and an `options.cfg` naming it, clears old logs, uploads and runs
`ThiefPPC.bin`, downloads `ThiefPPC-Debug.log`, `THIEFAUTOTEST.log`,
`THIEFPROF.csv`, `THIEFTRACE.txt` and every screenshot into `.hw-out/`,
restores the normal `options.cfg`. Exit code 0 only on `result=pass`; a
run record goes to `.macdbg/runs/`. No timeout and no port lock: runs can
be as long as needed (`--max-wait` only says when a run counts as hung).
The script runner comes with the platform layer from Siedler4-PPC
(`s4_autotest.c` → `thief_autotest.c`, options.cfg `autotest=`); keep
scripts in `tests/autotest/`. The same run without machw.py:
`project_autotest --script tests/autotest/x.txt [--overrides k=v …]
[--capture N]` (background job → `job_wait`).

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
`tools/compare_screens.py WIN.png MAC.png OUT`.

## macdbg tools directly

- `project_run` (upload the build, launch, wait for quit, collect logs
  into a run record), `project_logs`, `project_status`.
- Files (agent paths are absolute, `/Powerbook G3 OS922/Coding/ThiefMac/…`):
  `ls`, `get`, `put`, `rm`, `tail --path` (live log while the game runs).
- Remote control: `screenshot` (PNG of the Mac's screen), `click`, `key`,
  `type_text`, `ps`, `app_quit` (a hung game; often saves the user's
  Cmd-Opt-Esc).
- `video_start`/`video_stop`, `run_mark` + `commit` (Tested-on trailer).
- Optional: the client library `client/macdbg.c` of macdbg
  (MDB_Log/MDB_Checkpoint/MDB_VAR, live log, crash detection, profiler) and
  JSON scenarios (`project_test`). The port's own autotest runner stays the
  main test path.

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
working only when the log and the pictures both confirm it. Ask the user
only for things outside the app (power, cables, the Mac's screen, by-ear
checks); everything inside the app goes through macdbg.

RAVE runs (since m4.1): `--hardware` adds `game_hardware=1`,
`--game-size 800,600` sets `game_screen_size`; shots are read back from
the engine's draw buffer. Script commands for diagnosis: `hwdebug N`
(`Dark/portal.h`). Example: `tools/machw.py autotest
tests/autotest/m4_1.txt --mission 1 --hardware --out .hw-out/m4_1`.

## Status (2026-11-07)

`run` verified with the RAVE probe (m0.3). `autotest` waits for the game
build with its script runner.

2026-11-28: switched from the classic-mac-hardware MCP (RumpusFTP +
LaunchAPPLServer) to macdbg; `machw.py` keeps its command line.
