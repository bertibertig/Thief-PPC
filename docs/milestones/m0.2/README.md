# m0.2 — the Windows reference runs (2026-11-07)

Training mission, software renderer (left) and Direct3D 6 (right), same
start position:

![Training, software | D3D6](thiefref-training-side.png)

| Main menu | Difficulty |
|---|---|
| ![](thiefref-main-menu.png) | ![](thiefref-difficulty.png) |

- Machine: Linux host, `tools/thiefref.sh` — OldDark DromEd 1.37 from
  `tools/OldDark Installs` in a symlinked copy of the GOG tree (NewDark
  files, patch archives and wrappers removed), GE-Proton 11-11 with
  wined3d, private Xvfb `:80` at 640x480 16-bit, sound into a null sink.
- Front end: `THIEFREF_STARTUP=main_menu` (DromEd command) shows the German
  "Dark Project – Der Meisterdieb, Director's Cut" main menu and the
  difficulty screen. Continuing from there into a mission crashes DromEd
  (gadget assert, then `region_destroy`), so missions start directly.
- Missions: default startup `load_file miss1.mis; game_mode` (training,
  the owner's choice as the test scene). Renderer: `THIEFREF_HW=0|1`
  writes `game_hardware 0|1`; DromEd uses hardware when the variable is
  missing (`ScrnModeGetConfig`).
- Verified with a ddraw trace: hardware mode draws through
  `IDirect3DDevice3` (3.7 M calls in 45 s), software mode only
  initialises Direct3D.
- Seen: in D3D mode the locked door with the keyhole is not drawn (wined3d
  or object rendering; to check before using D3D pictures as reference).
  Movies are off (`no_movies`): no Indeo 5 under Proton.
