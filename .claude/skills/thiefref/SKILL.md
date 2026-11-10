---
name: thiefref
description: Run the original OldDark Thief Gold 1.37 engine (DromEd build, German GOG data) under Proton on a private, invisible Xvfb display via tools/thiefref.sh, in the software or the Direct3D 6 renderer, and drive it with keys/clicks/screenshots to see how the original behaves or looks. Use whenever a port feature must be compared with the original; never run the game on the user's desktop.
---

# Windows reference (OldDark Thief Gold under Proton)

`tools/thiefref.sh start|shot|click|move|key|type|view|run|wine|log|status|stop|reset`
(full help at the top of the script).

## Setup (once)

`local.env`: `THIEF_INSTALL_DIR` (GOG tree), `THIEF_OLDDARK_EXE`,
`PROTON_DIR` (tested: GE-Proton 11-11), `THIEFREF_DIR` (prefix + game
copy, outside the repo).

## How it runs

- Private Xvfb `:80` (Siedler uses `:79`, JA2 `:77`, Mana `:78`), size
  `THIEFREF_RES` (default the game mode `THIEFREF_MODE`, 640x480).
- The install tree is never written to: the game runs from
  `$THIEFREF_DIR/game` (`cp -rs`), with NewDark's files removed and the
  OldDark `Dromed.exe`, `DarkDlgs.dll`, configs as real copies. Wine's own
  ddraw/dinput/dsound (`PROTON_USE_WINED3D=1`).
- Configs written at every start: `install.cfg` (German, `res` only),
  `user.cfg` (16-bit full screen, `game_hardware $THIEFREF_HW`,
  `no_movies` unless `THIEFREF_MOVIES=1`).
- Renderer: `THIEFREF_HW=0` software portal renderer (reference for
  emulators and the PowerBook software path), `1` Direct3D 6 (reference
  for RAVE). Always write the variable: without it DromEd defaults to
  hardware.
- Start commands: `THIEFREF_STARTUP` (DromEd commands separated by `;`,
  written to `Cmds/StartUp.cmd`). Default `load_file miss1.mis;game_mode`
  = the training mission; `main_menu` = the front end.
- Sound into the PulseAudio null sink `thiefref_null` unless
  `THIEFREF_AUDIO=1`.
- Only the reference's own process is touched (path under
  `THIEFREF_DIR`). Never stop, signal or screenshot a Thief/DromEd the
  user runs (e.g. through Heroic).

## Driving it

```bash
THIEFREF_HW=0 tools/thiefref.sh start
sleep 25; tools/thiefref.sh shot .thiefref-out/training-sw.png   # then Read it
tools/thiefref.sh key Escape       # xdotool key names; game binds in Default.bnd
tools/thiefref.sh stop
```

- `shot` and Read before clicking somewhere new.
- Colours: the software game mode is 8-bit through `DARKPAL`, and Wine
  shifts its colours on the way to the screen, so `shot` is good for
  layout but not for colour comparisons. For those, `key l` runs the
  game's `screen_dump`, which writes the true picture as `dumpNNN.pcx`
  into `$THIEFREF_DIR/game`. Move the files out afterwards: they are
  game data.

## Single places of a mission (test positions)

Named positions per mission in `tests/locations/<mission>.txt` (eye x y z,
heading pitch bank in degrees; `start` is the player start), handled by
`tools/thiefcam.py` (`list miss1`, `line miss1 NAME`). The port reaches
the same positions (`machw.py autotest --mission 1 --at NAME`).

```bash
tools/thiefref.sh goto big_hall            # free camera (player_cam_load), instant
tools/thiefref.sh goto -55,0,5.6,180,0,0   # or coordinates
tools/thiefref.sh where                    # camera position (player_cam_save)
tools/thiefref.sh where stairs_top a note  # add it as a named position
THIEFREF_HW=0 THIEFREF_AT=big_hall tools/thiefref.sh start   # player starts there
tools/thiefref.sh hold w 1.5               # walk (keydown/keyup)
tools/thiefref.sh cmd add_hp 0             # any DromEd console command
```

- `goto` detaches the camera (render comparisons; the player stays);
  `THIEFREF_AT` moves the player start in the game copy's mission
  (physics, AI, scripts from there; the player falls to the floor).
  Without `THIEFREF_AT` the next start restores the original mission.
- Useful console commands (`cmd`): `add_hp 0` (full health),
  `ai_aware_of_player` / `ai_sleep_all` (AI off), `show_stats`,
  `player_cam_control 3` (camera back on the player).
- `run` scripts take `cmd`, `goto`, `where`, `hold` as well.
- Screenshots stay in `.thiefref-out/` (git-ignored); only milestone
  pictures go to `docs/milestones/`.
- `wine CMD` runs tools in the same prefix; for short tools use
  `$PROTON_DIR/files/bin/wine` with `WINEPREFIX=$THIEFREF_DIR/compatdata/pfx`
  exported, never the user's `~/.wine`.

## Known problems (docs/todo.md)

- Front end → New Game → mission crashes DromEd (gadget assert,
  `region_destroy`): start missions with `THIEFREF_STARTUP` instead.
- D3D mode under wined3d: the keyhole door at the training start is
  missing; the software mode shows it.
- Movies: no Indeo 5 decoder in Proton; compare the port's movies with
  ffmpeg's decode.

## Status (2026-11-08)

Working: German main menu, difficulty screen, training mission in both
renderers at 640x480/16-bit (m0.2); test positions, teleports, console
commands and walking (m3.1). Not yet: other resolutions, recorded sound.
