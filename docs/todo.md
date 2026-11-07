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
- [ ] Ghidra import of the OSMs (`gen.osm`, `convict.osm`, `missNN.osm`);
      REA session.
- [ ] Classify modules: game / editor-only / Shock (`shk*`) / tech lib /
      CRT / asm (no line table).
- [x] `thiefref`: OldDark DromEd 1.37 under Proton on Xvfb `:80`, German
      main menu, training mission in software and D3D6 (m0.2).
- [ ] thiefref: why the locked door is missing in D3D mode (wined3d?).
- [ ] thiefref: front end → mission crash (gadget assert, `region_destroy`);
      needed for scripted runs through the menus.
- [ ] thiefref `run` scripts for the training (walk to the first door,
      pick up items) as the reference for m3/m5.
- [ ] `re/formats/`: CRF, TagFile, `.bin` models, motions, string files.
- [x] m0.3: RAVE probe on the PowerBook (FTP user `macthief`, machine
      `powerbook-g3-thief`): CL8, two-pass lightmap, fog, alpha ok.
- [ ] `tools/machw.py` + `mac-hw-test` skill for Thief (autotest runner
      with shots), from Siedler4-PPC.
- [ ] Skills from Siedler4-PPC adapted (`thief-re`, `thief-build`,
      `thiefref`, `mac-hw-test`, `os9-emu`, `thief-profile`).
- [ ] Copy `Platform/` from Siedler4-PPC, rename `s4_*`.

## Polish (final phase)

(empty)
