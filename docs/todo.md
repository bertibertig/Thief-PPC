# Todo

## Phase 0 — start here

- [ ] Retail Thief Gold 1.37 `THIEF.EXE`: owner has ordered the CD
      (2026-11-07); until it arrives, work from DromEd 1.37. When it
      arrives: diff its function set against DromEd's game modules and
      make it the thiefref executable.
- [x] `tools/cv4_symbols.py`: CodeView NB11 of DromEd 1.37 →
      `re/symbols/{functions,modules,sources}.csv` (m0.1).
- [x] Ghidra project `re/ghidra/` for DromEd 1.37 with the CodeView names
      (16,210 functions, m0.1).
- [x] Ghidra import of the OSMs (`gen.osm`, `convict.osm`, `missNN.osm`;
      no CodeView, names from decorated exports).
- [ ] OSM analysis: script classes per module (`cScr_*`, `Std*`), the
      script service interfaces they call; REA session.
- [x] Classify modules: game / `editor?` (name heuristic) / Shock / tech
      / CRT / asm (29 modules without line table → `todo-asm`).
- [ ] Confirm the editor-only set against the retail `THIEF.EXE`.
- [x] `thiefref`: OldDark DromEd 1.37 under Proton on Xvfb `:80`, German
      main menu, training mission in software and D3D6 (m0.2).
- [ ] thiefref: why the locked door is missing in D3D mode (wined3d?).
- [ ] thiefref: front end → mission crash (gadget assert, `region_destroy`);
      needed for scripted runs through the menus.
- [ ] thiefref `run` scripts for the training (walk to the first door,
      pick up items) as the reference for m3/m5.
- [x] `re/formats/`: TagFile, `WR` world rep (all 17 missions byte-exact),
      TXLIST + texture families, CRF (m0.4).
- [ ] `re/formats/`: `.bin` object models, `.mc/.mi` motions, `.str`
      strings, `.fon` fonts, `BRLIST`/`ObjVec`/`ROOM_DB` chunks, the WR
      cell field +0x1C and the 0x28-byte light records.
- [x] m0.3: RAVE probe on the PowerBook (FTP user `macthief`, machine
      `powerbook-g3-thief`): CL8, two-pass lightmap, fog, alpha ok.
- [x] `tools/machw.py` for Thief (`run` for test apps verified with the
      RAVE probe; `autotest` waits for the game's script runner).
- [x] Skills from Siedler4-PPC adapted (`thief-re`, `thief-build`,
      `thiefref`, `mac-hw-test`, `os9-emu`, `thief-profile`).
- [x] Copy `Platform/` from Siedler4-PPC, rename `s4_*` (2026-11-07,
      Phase 1 start).
- [ ] Copy `tools/os9-emu.sh`, `tools/compare_screens.py`,
      `tools/host_run.sh` from Siedler4-PPC.

## Phase 1 — platform layer + host build

- [x] `Platform/` from Siedler4-PPC (win32_*, ddraw, dsound, sdl.c,
      autotest, profiler, trace, rave_mac, gdi_text, cursor), Siedler bits
      removed; `retro68/CMakeLists.txt` builds `ThiefPPC.bin`.
- [ ] sdl2macos9 as a git submodule (`retro68/third_party/sdl2macos9`,
      laulandn/sdl2macos9 commit ecad0d6); for now `SDL2MACOS9_DIR` in
      `local.env` points at Siedler4-PPC's checkout (the clone was blocked
      in the 2026-11-07 session).
- [x] namedres read path reconstructed: `filestrm`, `zipstrm` (zlib
      inflate), `storezip` (central directory, substorages), `pathutil`,
      `pcx`; sndsrc `imaadpcm`; lg `lgassert`/`lglog`; dev2d
      `gr_init_bitmap` (part). Host test: MAIN.PCX and
      `Garrett/German/garstrn1.wav` bit-exact against ffmpeg.
- [x] m1.1 on the PowerBook (stand-in WinMain in `Dark/Unported.cpp`:
      MAIN.PCX + speech sample, `tests/autotest/m1_1.txt`, 2026-11-07).
      Not checked by ear (play position logged); released as m1.1.
- [x] Opening `snd.crf`: 4.2 s → 255 ms on the PowerBook (2026-11-08):
      `cFileStream` read cache, lgalloc instead of Retro68's
      one-`NewPtr`-per-`malloc` (findings "Allocator").
- [x] lgalloc reconstructed (`membase`, `stdalloc`, `heap`, `poolimp`,
      `multpool`, `primallc`, `memcore`; CRT override in `Dark/main.cpp`);
      host stress test `tests/host/lgalloc_test.cpp`.
- [ ] lgalloc rest: `cMemAllocTimer`, `cHeapDebug` (off by default),
      `pool.cpp` (`PoolCreate`…), `memall.c` (`CallocNorm`),
      `AllocPickAllocCap` (needs the Mac's memory size); `tmpalloc`.
- [ ] storezip: Enumerate*/content iterator, hash sets (cpptools
      `cHashSet`), store manager (`storeman`, `storedir`, `defstfct`,
      `zipstfct`), `cFileSpec`/`cFilePath` (cpptools).
- [ ] 8-bit display: palettized DirectDraw surfaces (the software
      renderer is 8-bit), CLUT on the Mac screen or palette conversion at
      present.
- [ ] Reconstruct the startup chain: `entrywin` WinMain → appcore
      `_AppMain` → `init.cpp` CoreEngineCreateObjects/AppInit (retail
      variant of `initedit.cpp`), comtools aggregates, lgalloc, config
      (`config.obj`, `cfg.obj`), gameshell, dispdev, dev2d/g2, res/namedres
      resource manager, sound/sndsrc on DirectSound, input.
- [ ] Remove the boot stand-in once the real startup reaches the main
      menu (Phase 2).

## Polish (final phase)

(empty)
