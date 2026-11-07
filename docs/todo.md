# Todo

## Phase 0 — start here

- [ ] Retail Thief Gold 1.37 `THIEF.EXE`: owner has ordered the CD
      (2026-11-07); until it arrives, work from DromEd 1.37. When it
      arrives: diff its function set against DromEd's game modules and
      make it the thiefref executable.
- [ ] `tools/cv4_symbols.py`: parse CodeView NB11 of DromEd 1.37
      (modules, segment ranges, public symbols, line tables) →
      `re/symbols/functions.csv` + Ghidra import script.
- [ ] Ghidra project `re/ghidra/` for DromEd 1.37 and the OSMs; REA.
- [ ] Classify modules: game / editor-only / Shock (`shk*`) / tech lib /
      CRT / asm (no line table).
- [ ] `thiefref`: OldDark DromEd 1.37 (game mode) under Proton on Xvfb `:80`,
      software and D3D6; German main menu, Mission 1, screenshots.
- [ ] `re/formats/`: CRF, TagFile, `.bin` models, motions, string files.
- [ ] RAVE probe app on the PowerBook (CLUT8 textures, OpenGL blend, fog,
      texture memory), reusing Siedler4-PPC `rave_mac.c`.
- [ ] Skills from Siedler4-PPC adapted (`thief-re`, `thief-build`,
      `thiefref`, `mac-hw-test`, `os9-emu`, `thief-profile`).
- [ ] Copy `Platform/` from Siedler4-PPC, rename `s4_*`.

## Polish (final phase)

(empty)
