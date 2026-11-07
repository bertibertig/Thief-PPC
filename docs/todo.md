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
- [ ] Copy `Platform/` from Siedler4-PPC, rename `s4_*` (with
      `s4_autotest.c`, `s4_prof.c`, `tools/os9-emu.sh`,
      `tools/compare_screens.py`).

## Polish (final phase)

(empty)
