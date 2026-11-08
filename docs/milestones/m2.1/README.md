# m2.1 — Intro, main menu, New Game, briefing into the training (2026-11-08)

![Intro movie on the PowerBook](powerbook-intro.png)

The port now starts like the game: the intro movie, then the German main
menu, "Neues Spiel" opens the difficulty screen, "Training Anfangen"
plays the training's briefing movie B01. Loading `miss1.mis` follows in
Phase 3.

![Main menu (stand-in) on the PowerBook](powerbook-main-menu.png)

![New Game screen (stand-in) on the PowerBook](powerbook-new-game.png)

![Briefing B01 on the PowerBook](powerbook-briefing-b01.png)

What is reconstructed and what stands in:

- **Movies**: `Platform/thief_movie.cpp` stands in for actmovie
  (DirectShow): the AVI reader from Mana PPC, FFmpeg 4.3's Indeo 5
  decoder (LGPL, `retro68/third_party/indeo`), YUV 4:1:0 to 16-bit
  doubled into the 640x480 canvas, PCM through a Sound Manager channel,
  any key or click skips. `MoviePlaySynchronous` (movie.cpp 0x00423B10)
  is reconstructed.
- **Startup** (stand-in WinMain): the mission loop's states from
  `cMissionLoopClient::OnFrame` (0x00591440): intro unless `skip_intro`
  (then written to cam.cfg), main menu, New Game, the mission's flags from
  MISSFLAG.STR (`miss_1: "no_loadout"`), briefing `B01` unless
  `no_briefing`.
- **Menus** (stand-in, `Dark/UnportedMenu.cpp`): drawn from the original
  resources the way `cDarkPanel` lays them out: panel picture, `*R.BIN`
  rectangles, German strings, FONTAA36/FONTAA20 on a 16-bit canvas, the
  main menu's animations and logo, hover and selection colours, and the
  game's mouse pointer (CURSOR.PCX with its own palette, drawn over the
  panel; a move refreshes only its old and new squares). Not yet the
  original's code: colours from thiefref screenshots, linear coverage
  blending, and only the buttons on the way into a mission work
  (docs/todo.md Phase 2 "Open").

Machine: PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2, build
`retro68/build-german-debug`:

```sh
python3 tools/machw.py autotest tests/autotest/m2_menu.txt
python3 tools/machw.py autotest tests/autotest/m2_movies.txt  # after uploading the port's cam.cfg
```

Verified:

- **PowerBook**: both autotests `result=pass`. Intro 423 of 466 frames
  shown in 31 s (42 dropped), B01 290 of 310; the owner listened to the
  movie sound on the PowerBook: it plays correctly. Main menu about 11 frames
  per second while the animations run.
- **Host** (`tools/host_run.sh`) against thiefref (m0.2): the New Game
  screen differs in 0.07 % of the pixels (mean difference 0.11); the main
  menu in 3.3 % (other hovered button, pointer, animation phase).
