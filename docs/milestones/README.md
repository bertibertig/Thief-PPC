# Milestones

One folder per milestone (docs/plan.md "Visible results"): what was shown,
on which machine, with which build, and the screenshots.

Screenshots show game content and are kept here by the owner's decision
(private repository, 2026-11-07). They must be removed before the
repository is ever made public.

| Milestone | Date | Shown | Release |
|---|---|---|---|
| [m0.1](m0.1/) | 2026-11-07 | Code map of OldDark Thief Gold 1.37 from its own CodeView debug info: 15,000 functions in 1792 modules, Ghidra project with the original names | [m0.1](https://github.com/bertibertig/Thief-PPC/releases/tag/m0.1) |
| [m0.2](m0.2/) | 2026-11-07 | Windows reference (OldDark under Proton): German main menu, difficulty screen, training mission in the software and the Direct3D 6 renderer | [m0.2](https://github.com/bertibertig/Thief-PPC/releases/tag/m0.2) |
| [m0.3](m0.3/) | 2026-11-07 | RAVE probe on the PowerBook (Rage LT Pro): CL8 textures, two-pass lightmaps, depth fog, alpha blending all work | [m0.3](https://github.com/bertibertig/Thief-PPC/releases/tag/m0.3) |
| [m0.4](m0.4/) | 2026-11-07 | World rep (`WR` chunk) of the training mission decoded from DromEd 1.37: a host viewer draws the start view with the original textures and lightmaps, next to the reference | [m0.4](https://github.com/bertibertig/Thief-PPC/releases/tag/m0.4) |
| [m1.1](m1.1/) | 2026-11-07 | ThiefPPC on the PowerBook: MAIN.PCX from `intrface.crf` with its palette and Garrett's German training line from `snd.crf` (IMA ADPCM), through the reconstructed namedres/sndsrc code | [m1.1](https://github.com/bertibertig/Thief-PPC/releases/tag/m1.1) |
| [m1.2](m1.2/) | 2026-11-08 | Game's 8-bit display path (palettized primary, palette dim/restore), lgalloc as the allocator, `snd.crf` opens in 0.2 s instead of 4.2 s; same pictures on PowerBook and QEMU; Phase 1 closed | [m1.2](https://github.com/bertibertig/Thief-PPC/releases/tag/m1.2) |
| [m2.1](m2.1/) | 2026-11-08 | Intro movie (Indeo 5), German main menu and New Game screen (stand-in drawn from the original resources), briefing B01 on the way into the training, on the PowerBook | [m2.1](https://github.com/bertibertig/Thief-PPC/releases/tag/m2.1) |
| [m3.1](m3.1/) | 2026-11-08 | Training mission's world rep loaded on the PowerBook by the reconstructed tag file and world rep code (1104 cells in 0.3 s, player start and test positions in their cells); test positions and teleport hooks for reference and port | — |
| [m3.2](m3.2/) | 2026-11-08 | Training mission drawn by the software portal renderer on the PowerBook (textures from `fam.crf`, lit surfaces, sky), next to thiefref at seven test positions; 22–25 fps at 640x480 16-bit; free camera | — |
| [m3.3](m3.3/) | 2026-11-08 | Training mission's objects drawn on the PowerBook (models from `obj.crf` with GIF textures, object lighting with shadows through the portals), next to thiefref at nine test positions; 20–24 fps; free camera with keyboard and mouse | — |
| [m3.4](m3.4/) | 2026-11-10 | Training mission's creatures on the PowerBook: keeper, guard and rope meshes from `mesh.crf`, posed from `CRET_SYSTEM` and playing their idle motions from `motiondb.bin`/`motions.crf`, next to thiefref (Direct3D) at four test positions; 18.8 fps at the keeper | — |
| [m3.5](m3.5/) | 2026-11-10 | The player walks through the training mission on the PowerBook: reconstructed player physics against the world rep (spherecaster, contacts, step-up, sliding along walls), walking speeds and keyboard turning as in 1.37, next to thiefref (start height, walk into the start room's corner, the west hall); about 50 ms per frame while walking | — |
| [m3.6](m3.6/) | 2026-11-10 | The player's moves on the PowerBook: head bob and landing (player motions from the 1.37 table), crouch, lean and jump through the reconstructed binds, next to thiefref in the start room's corner (crouched eye 3.59 vs 3.60, leaning left within 0.05) | — |
| [m3.7](m3.7/) | 2026-11-10 | Renderer colours as OldDark 1.37 shows them: its software game mode is 8-bit through `DARKPAL` (Wine shifted the reference's screenshots); reconstructed inverse palette and light/water table equal to the reference's in memory; the PowerBook's pictures within one level of the game's own dumps on 84–99 % of the pixels | — |
| [m3.8](m3.8/) | 2026-11-10 | Water as OldDark 1.37's software renderer draws it: the `water` family's transparent surface texture over the floor seen through the haze clut, and the world above seen from inside the pool through the reconstructed clut chain; next to the game's own dumps on the PowerBook | — |
| [m3.9](m3.9/) | 2026-11-11 | Flowing water as in OldDark 1.37: the `CELL_MOTION` chunk, the media's motion per sim frame and the water texture placed by its moving centre and angle; the pool's slide and a turning patch on the PowerBook match 1.37's frames at a known sim time | — |
| [m3.10](m3.10/) | 2026-11-11 | The game on its reconstructed object database: object system, property and link managers, inheritance, `dbfile` and the difficulty preparation load the training mission on the PowerBook; renderer, lights, creatures and player start read the properties; same pictures and frame times as before, database load 6.1 s | — |
