# Plan

## Goal

"Thief Gold" (Looking Glass Studios 1999, Dark Engine; German GOG
release, `install.cfg` `language german`) as a native PowerPC application
for Mac OS 8.6–9.2.2 that looks and plays like the Windows game, with
**both renderers of the original**: the software renderer (every Mac,
QEMU, DingusPPC) and the hardware renderer on **RAVE** (QuickDraw 3D
Accelerator, real hardware only: PowerBook G3 Lombard).

Same approach as the sister project Siedler4-PPC (`../Siedler4-PPC`,
"Variante D"): the game is reconstructed from the Windows binaries into
hand-written C/C++ on a Mac OS 9 implementation of the Windows/DirectX
APIs it calls. The leaked Dark Engine source is a reading reference only
(see "Source reference: darkengine"); no source code enters the port.

## What `game_data/` contains (2026-11-07, details in findings.md)

| Part | What it is | Use in the port |
|---|---|---|
| `THIEF.EXE` (4.7 MB, 2019-06-15, MSVC 9) | **NewDark 1.27** (TTLG community engine) — Direct3D 9 only, `d3dx9_43.dll`, OpenAL/DirectSound, SSE/MMX paths, FMSel, Squirrel scripts, ffmpeg.dll movies; **no software renderer** | Not the port base. Reference for gameplay only. |
| `tools/OldDark Installs/Thief1 Gold 1.37 Dromed/Dromed.exe` (7.6 MB, 1999-09-23) | **OldDark** Dark Engine of Thief Gold 1.37 (the editor build: the full game plus DromEd), **with embedded CodeView NB11 debug info** (3.3 MB: 1792 object modules, 1179 with source line tables, ~13.5k public names, FPO) | **Port base** (see "Which engine") |
| `tools/OldDark Installs/Thief1 1.33 Dromed/Dromed.exe` | Thief 1 1.33 DromEd, same kind of symbols | Cross-check |
| `*.osm` (`gen.osm`, `convict.osm`, `missNN.osm`, 1999) | Original mission script modules (x86 DLLs, Looking Glass script services) | Reconstructed too (Phase 5), linked statically |
| `res/*.crf` | Zip archives (Deflate; `snd.crf` 181 MB **stored**): PCX/GIF textures (8-bit palettized), `.bin` meshes/models, motions, German interface/books/strings | Read through a zip reader; `snd.crf` by seeking (no inflate) |
| `snd.crf` WAVs | IMA ADPCM (Microsoft layout), mono 22.05 kHz, German speech | Decoded to the Sound Manager in software |
| `movies/*.AVI` | **Indeo 5** (IV50) 320x240 15 fps, PCM u8 stereo 22.05 kHz | Indeo 5 decoder (Mana PPC already ports Indeo 4 from FFmpeg; Indeo 5 shares `ivi_common`) |
| `miss*.mis`, `dark.gam`, `*.cow`, `.sav` | Tag files (LG "TagFile" format), 1999 originals; `*.mis.dml` are NewDark patches | Read field by field (little-endian); DML ignored like OldDark does |
| `DromEd.exe` (root), `darkdlgs.dll`, `fmsel.dll`, `D3DX9_43.dll`, `OpenAL32.dll`, `ffmpeg.dll`, `lgvid.*`, `tools/` | NewDark editor and helpers | Out of scope |

## Which engine: OldDark, not NewDark

1. **Renderers.** OldDark has exactly the two renderers the port needs:
   the portal software renderer (`portal.obj`, `portdraw.obj`, `ptmap*`,
   `ptsurf.obj`/`ptsurf16.obj` surface cache, `pt_clut.obj` light tables,
   `g2`/`dev2d` 8- and 16-bit canvases) and the Direct3D 6 hardware
   renderer (`lgd3d`: `d6Prim_s`, `d6Render`, `d6Frame`, `d6Intfc`,
   `d6Enum`; `porthw.obj`, `ptdrawhw.obj`). NewDark dropped software
   rendering and needs Direct3D 9 (shaders, render targets) — nothing on a
   G3 can provide that.
2. **Hardware class.** OldDark was written for the requirements below
   (Pentium 166, 32 MB, no 3D card required); NewDark needs several times
   that.
3. **Symbols.** The 1.37 DromEd carries CodeView NB11 debug info: every
   function's name (C and mangled C++ signatures), its object module
   (= source file name, e.g. `x:\prj\tech\libsrc\lgd3d\d6Frame.cpp`,
   `...\campatch\obj\...\src\opt\portal.obj`) and line tables. This is far
   more than Siedler IV had (RTTI and assert strings only): the module map
   and `functions.csv` come straight out of the debug info.
4. **Data.** The GOG mission and resource files are the 1999 originals
   (OldDark loads them; NewDark adds DML patches on top).

Consequence: the port reconstructs **Thief Gold 1.37 (OldDark)**. The
retail `THIEF.EXE` 1.37 is not in `game_data/`; the game build is the
DromEd code minus the editor modules (the retail exe was built from the
same sources without `EDITOR`). Open: if the user has the original
CD's `THIEF.EXE` 1.37, it becomes the exact reference for "which code is
in the game" (Phase 0 question to the owner).

## Source reference: darkengine (owner's decision 2026-11-08)

`dima424658/darkengine` (GitHub, checked out outside the repository at
`$DARKENGINE_REF_DIR`, never a submodule): the Dark Engine source from the
unauthorized 2010 leak (Thief 2 tree, `r:/t2repos/thief2`, up to 2000-03)
plus a 2026 modernization (D3D11/OpenGL, SDL2, OpenAL, x64; MIT for the new
parts only, the historical source has no licence).

Goal: speed up the reverse engineering. The port's own code stays MIT
and must not become a derivative of the leaked source, so the tree is
used like a map, never like a template:

- **Facts, not expression.** What may be taken from it: where to look
  (which function does what), names (most are in the CodeView symbols
  anyway), constants, struct field order and sizes, file-format layouts,
  the idea of an algorithm. Not taken: code, its structure line by line,
  comments, tables, local variable names, header files. This applies to
  the MIT modernization parts too, unless the owner decides per file
  (with its MIT notice kept).
- **Confirm in DromEd 1.37 where possible**, and record the fact with
  the binary address (`re/symbols/`, `re/formats/`, `docs/findings.md`),
  never with a quote from or a line reference into the leaked tree.
- **Understanding mechanics (owner's decision 2026-11-08).** Where Ghidra
  or REA are not enough to understand how something works — game
  mechanics, AI, physics, decoders and file formats, the renderers — the
  tree may be read to understand it. The result is then checked against
  the original's behavior (thiefref under Proton, screenshot or data
  comparison, the binary where it is visible) and the finding notes
  "understood via darkengine, verified by …". The tree is Thief 2 (2000),
  the port Thief Gold 1.37 (1999-09): where they differ, the original
  wins.
- **Two steps.** Read the source and the binary, write the facts down
  (findings / format notes / a short function note); then write the C/C++
  from those notes and the Ghidra view, not with the leaked file open
  beside it. Our own structure, naming of locals, comments and
  PowerPC-oriented code.
- Nothing from the tree in the repo, the commit messages or the issue
  tracker: no files, snippets or quotes; file and function names only.
- **Not covered by the tree:** the D3D6 `lgd3d` (`d6*` modules, replaced
  by D3D11; the RAVE path comes from the binary), the Win32 `wdisp*`/
  `wappcore`/`dsample` platform modules (own `Platform/`), the zlib
  `inf*` modules, Thief 1-only functions (`Rand250`).
- The original's x86 assembler (`g2` `ptmap*`, `dev2d` `fl8*`,
  `r3d`/`matrix`/`star`; 50 `.asm` files) shows what the `todo-asm`
  modules compute; the PowerPC C versions are written anew from that.

Residual risk (no legal advice): reading leaked source can be argued to
taint a reimplementation, and the decompilation of the binary is a grey
area of its own; the rules above keep the port's code independent
expression based on facts verified in the user's own copy of the game.
The MIT licence covers only the port's own code, never game data or
anything from the leaked tree.

## System requirements: Windows → PowerPC Mac

Windows (box): minimum Pentium 166, 32 MB, 210 MB disk, SVGA 1 MB,
DirectX 6 sound, 4x CD; recommended Pentium (II) 266, 64 MB, 230 MB,
3D accelerator 4 MB, A3D/EAX sound, 8x CD.

| | Windows | Comparable PowerPC Mac (performance class) | Port target (to be confirmed by measurement, Phase 8) |
|---|---|---|---|
| **Minimum** | Pentium 166, 32 MB, 1 MB SVGA, software renderer | **PowerPC 604e 180–200 MHz** (Power Macintosh 7300/8600/9600, clones) or 603e 240 MHz class; SPECint95 ~7 vs. ~4.7 for the P166, the margin pays for Mac OS 9 and C instead of the original's x86 assembler texture mappers | **G3 233 MHz** (Beige G3, iMac Rev. A), **64 MB** (Mac OS 9 itself needs ~20–30 MB), software renderer at 640x480 in 256 colours (the original's software mode is 8-bit) |
| **Recommended** | Pentium II 266, 64 MB, 3D card 4 MB VRAM | **PowerPC G3 266–333 MHz with an ATI Rage Pro / Rage LT Pro (RAVE driver), 4–8 MB VRAM** (Beige G3 266, PowerBook G3 Wallstreet/Lombard, iMac 266/333) | **PowerBook G3 Lombard 333 MHz, Rage LT Pro 8 MB, 128 MB** (= acceptance machine), RAVE renderer 640x480/800x600 16-bit |

- Sound: no A3D/EAX on the Mac. The original's 3D sound is its own
  propagation through the room database plus pan/volume on DirectSound
  buffers; the Sound Manager gives the same stereo result ("DirectX 6
  compatible" level). EAX/A3D reverb is not reproduced.
- The original's x86 inner loops (texture mapper, surface cache builder,
  `fl8*`/`gen*` 2D blitters) are hand-written assembler (modules without
  source lines in the debug info); on the Mac they become C written for
  the PowerPC (no float→int in inner loops: `fctiwz` costs a store/load).
- CD drive: not needed (GOG tree on the disk).

## 3D API: what maps best onto RAVE

Question from the owner: OpenGL, Direct3D or 3dfx Glide — which is the
easiest to turn into RAVE?

Facts from the binaries:

- **Thief Gold (OldDark) has only Direct3D 6** (`IDirect3D3`,
  `IDirect3DDevice3`, `IDirect3DViewport3`, `DrawPrimitive` with
  `D3DTLVERTEX`) besides software. **No Glide and no OpenGL** backend
  (no `glide2x`/`grGlide*`/`opengl32` anywhere in DromEd or the OSMs).
  NewDark has only Direct3D 9.
- `lgd3d` gets **screen-space vertices** from LG's own `r3d` transformer
  (`r3s_point`, `LGD3D_tex_coord`) and only rasterizes: triangle fans
  (`lgd3d_trifan`, `TrifanMTD` = multi-texture), points, lines; render
  states for alpha, blend (`blend_normal`/`trans`/`multiply`), z
  (`set_zcompare`, `set_zwrite`, `set_zbias`, `set_znearfar`), chroma
  key, palettized textures (`enable_palette`, `set_pal_slot`: "8 bit
  palettized or 15 or 16 bit RGB textures"), fog. Lightmaps either in one
  multi-texture pass (`_draw_surface_multitexture`, `g_multitexture`) or
  in a second pass multiplied onto the frame (`_draw_region_lightmap_only`,
  `lgd3d_set_light_map_method`).

Comparison in general:

| API | Fit for RAVE | Why |
|---|---|---|
| **Direct3D 6, TLVERTEX path (Thief's)** | **Best** | Pre-transformed, pre-lit screen vertices (x, y, z, 1/w, colour, u, v) are exactly RAVE's `TQAVTexture`/`TQAVGouraud`; `DrawPrimitive` fans → `QADrawTriTexture`/`QASubmitVerticesTexture` + `QADrawTriMeshTexture`; render states → `QASetInt`/`QASetFloat` tags (`kQATag_ZFunction`, `kQATag_Blend`, `kQATag_TextureOp`, `kQATag_ChannelMask`, …). Siedler4-PPC already maps D3D7 TLVERTEX 1:1 onto RAVE without a wrapper layer (findings "Hardware landscape"). |
| 3dfx Glide | Equally close in principle | Also a pure rasterizer with screen vertices and app-managed texture memory; but Thief has no Glide renderer, so there is nothing to port. |
| OpenGL | Hardest | Matrix stack, transforms, lighting, state machine would have to be emulated on top of RAVE; Thief has no GL renderer either. Apple OpenGL directly instead of RAVE: Retro68 ships no OpenGL SDK, and the Rage LT Pro's driver of record on Mac OS 9 is RAVE (Siedler decision 2026-11-02). |

**Decision: lgd3d's Direct3D 6 calls on RAVE**, as in Siedler4-PPC:
`Platform/` provides only the RAVE device (draw context, texture upload,
weak import of "QuickDraw(TM) 3D Accelerator"); the reconstructed
`lgd3d` calls RAVE directly where it called `IDirect3DDevice3`.

Known from Siedler for the PowerBook's "ATI 3DRage QD3D Rave Engine"
(optional flags 0x3F07F2BE, 6.3 MB texture memory): texture origin is
bottom left (`kQATexture_FlipOrigin`), vertices snap to whole pixels and
sampling is at pixel centres (shift u, v by half a texel gradient), RAVE
does not clip (clip fans at the draw context), draw buffer read back is
slow (~13 MB/s) so compose in video memory. Tested on the PowerBook
(m0.3, 2026-11-07): 8-bit CLUT textures (Thief's textures are palettized —
no 16-bit expansion), OpenGL-style blend factors (`kQABlend_OpenGL`, the
multiplicative lightmap pass `DST_COLOR, ZERO`), depth fog (start/end in
w), ARGB1555/4444 alpha all work. No
multi-texture on the Rage LT Pro → the original's two-pass lightmap path,
which `lgd3d` already has for cards without multi-texture.

Where RAVE has no hardware engine (QEMU, DingusPPC, Macs without a 3D
card) `lgd3d_init` fails like it does on a PC without a 3D card, and the
game uses the software renderer — the original's own fallback.

## Lessons from Siedler4-PPC taken over

| Siedler4-PPC lesson | Here |
|---|---|
| Variante D: reconstruct to hand-written C/C++, one file per original source file, original names; recompilation only as test oracle | Same. File names come from the CodeView module list instead of guesses. |
| `game_files/` never in git; pre-commit hook; `local.env` for paths | Same, folder is `game_data/` (both names ignored). Hook copied. |
| Platform layer from JA2/Mana/Siedler (Win32 subset, DirectDraw, timers, INI, autotest, profiler, host build) | Reuse `../Siedler4-PPC/retro68/Platform/` (win32_*, ddraw, dsound, rave_mac, s4_autotest/prof/trace → renamed). |
| D3D TLVERTEX maps directly onto RAVE; RAVE quirks (flip origin, pixel snap, no clipping, slow read back) | Applied from day one in `lgd3d`. |
| QEMU/DingusPPC always software; hardware renderer verified only on the PowerBook | Same testing rule (table below). |
| Reference under Proton on a private Xvfb, never touch the user's own games | `thiefref` with the OldDark exe under Proton (`:80`), DirectDraw/D3D6 through wined3d; software and D3D mode. |
| Real hardware via `classic-mac-hardware` MCP + `LaunchAPPL` through `machw.py` (MCP `execute_binary` drops after 45 s) | Same `machw.py`, since 2026-11-28 on macdbg (MacDbgAgent, project `thief`, no time limit; `MAC_HARDWARE.md`). |
| Performance first (count per-frame copies; draw into the window buffer; measure on the PowerBook) | Same, more critical: a 3D game at 20+ fps. |
| ~95 % goal, no rabbit holes; small deviations to the polish phase | Same. |
| Milestones with screenshots in `docs/milestones/` and a private release per milestone | Same; repository stays private while screenshots are in it. |
| Explicit byte swapping at every load site; never rely on struct layout | Same: tag files, `.bin` models, motions, saves. Saves stay compatible with Windows OldDark saves. |
| Determinism: x87 vs. PPC float, MSVC `rand()` | Less strict than Siedler (no lockstep), but physics/AI use floats: compare traces, keep MSVC `rand()`. |
| Ghidra + REA, symbols in `re/symbols/` | Plus a CodeView NB11 importer (`tools/cv4_symbols.py` → Ghidra script) as the first Phase 0 tool. |

## Architecture

```
retro68/
  Dark/              reconstructed game (OldDark 1.37), folders as in the
                     debug info: src/ (game: portal, render, ai, physics,
                     sound, script services, ui, …), editor modules left out
  Tech/              x:\prj\tech\libsrc\*: lgd3d, r3d, g2, dev2d, portal
                     helpers, res, namedres, tagfile, mp (motion), md
                     (models), sound/sndsrc, input, gadget/ui, font,
                     comtools, appcore, dispdev, timer, config, fix, …
  Osm/               the mission script modules (gen, convict, missNN),
                     linked statically, registered as on Windows
  Platform/          Win32 subset, DirectDraw (8- and 16-bit), DirectSound
                     on the Sound Manager (IMA ADPCM decode), DirectInput
                     (keyboard/mouse), RAVE device, Indeo 5 + AVI reader,
                     zip/CRF reader, autotest, profiler, trace;
                     from Siedler4-PPC
  third_party/       sdl2macos9 (submodule, as Siedler), zlib (inflate for
                     .crf), Indeo 5 (from FFmpeg, LGPL, as Mana's Indeo 4)
re/
  symbols/           functions.csv from CodeView (name, module, address,
                     size, status), types.h
  formats/           CRF, TagFile (.mis/.gam/.sav/.cow), .bin models,
                     motions, PCX/GIF, string files
tools/               cv4_symbols.py, thiefref.sh, machw.py, os9-emu.sh,
                     compare_screens.py, hooks/
```

## Renderers and testing

| Where | Renderer | Purpose |
|---|---|---|
| QEMU 9.2.2, DingusPPC 8.6 (no 3D) | software, always | functional smoke tests, 8.6 check before releases |
| thiefref (OldDark under Proton) | software (`game_hardware 0`) and D3D6 (`game_hardware 1`) | pixel and behaviour reference for each mode |
| PowerBook G3 Lombard | software **and** RAVE | acceptance of both; RAVE only verified here, performance only measured here |

Test levels as in Siedler: function level (x86 oracle, Unicorn), screen
level (same autotest script in thiefref, host build and Mac build,
`compare_screens.py`), behaviour level (player position, AI states,
object properties traced per frame), hardware acceptance (PowerBook).

## Visible results (owner's decision 2026-11-07)

As in Siedler4-PPC, every phase is split into milestones that each end in
something to look at:

- **Screenshots** of the milestone's scene on the PowerBook (and QEMU for
  the software renderer), next to the reference picture of the same scene
  (`thiefref`). They go into `docs/milestones/<m>/` with a README (machine,
  build, commit, what is shown, measurements); all other test pictures
  stay in the git-ignored `.thiefref-out/`, `.hw-out/`, `.emu-out/`. The
  repository stays private while they are in it.
- **Working build** of the milestone attached to a release of the private
  repository (tag `m<phase>.<n>`), without game data.
- A milestone counts only when it ran where it says (PowerBook for the
  Mac builds).
- **Test scene: the training mission** (`miss1.mis`, owner's decision
  2026-11-07): it shows the single functions (movement, doors, keys,
  lockpicks, sword, bow, light gem) one by one. Mission 2 and later only
  after the training plays.

| Milestone | What is shown |
|---|---|
| m0.1 | Code map from the CodeView debug info, Ghidra project with the original names — done 2026-11-07 |
| m0.2 | Windows reference: main menu, training mission in software and D3D6 — done 2026-11-07 |
| m0.3 | RAVE probe on the PowerBook: engine features, CL8/555/4444 textures, two-pass lightmap, fog, alpha (screenshot read back from the draw buffer) — done 2026-11-07 |
| m0.4 | World rep of the training mission decoded (`re/formats/wr.md`): host viewer draws the start view with textures and lightmaps next to thiefref — done 2026-11-07 |
| m1.x | ThiefPPC starts on the PowerBook: interface PCX from `intrface.crf` with the game palette; a speech sample plays — m1.1 done 2026-11-07 (stand-in startup); m1.2 done 2026-11-08 (8-bit palettized display, lgalloc, `snd.crf` in 255 ms) |
| m2.x | German main menu like thiefref; intro movie (Indeo 5) — m2.1 done 2026-11-08 on the PowerBook with a stand-in menu (intro, main menu, New Game, briefing B01 into the training); the reconstructed front end follows in Phase 6 |
| m3.1 | World rep of the training mission loaded by the reconstructed code on the PowerBook (cells, polygons, start position in the log) — done 2026-11-08 (294 ms; test positions and teleport hooks in reference and port) |
| m3.2 | Training mission rendered in software on the PowerBook (textures, lit surfaces, sky; free camera) — done 2026-11-08 (seven test positions next to thiefref, 22–25 fps at 640x480 16-bit; objects and exact colours open) |
| m3.3 | Objects of the training mission drawn on the PowerBook (models, textures, lighting) — done 2026-11-08 (nine test positions next to thiefref, 20–24 fps; AI/mesh models, particles and script states open) |
| m3.4 | Creatures of the training mission on the PowerBook (meshes, saved poses, idle motions) — done 2026-11-10 (four test positions next to thiefref in Direct3D mode, 18.8 fps at the keeper; AI behaviour beyond idle open) |
| m3.5 | Walk through the training mission (player physics against the world rep, no objects) — done 2026-11-10 on the PowerBook (start, step-up and corner against thiefref; ~50 ms per frame; QEMU passed later; object physics open) |
| m3.6 | The player's moves: head bob, landing, crouch, lean, jump — done 2026-11-10 on the PowerBook (crouch, lean and jump in the start room's corner against thiefref; climbing and swimming open) |
| m3.7 | Renderer colours as 1.37 shows them (8-bit game mode through DARKPAL, light table, inverse palette) — done 2026-11-10 on the PowerBook (seven test positions against the game's own screen dumps; within one level on 84–99 % of the pixels in six views; 16-bit screen kept) |
| m3.8 | Water in the software renderer (transparent surface texture, haze clut chain through medium boundaries) — done 2026-11-10 on the PowerBook (the pool from above and from inside against the game's dumps; 47 ms per frame in the pool; the flowing texture open) |
| m3.9 | Flowing water: the water texture moves as 1.37's cell motion does (`CELL_MOTION`, `MedMoUpdateCellMotion`, `portal_position_portal_texture`) — done 2026-11-11 on the PowerBook (the pool's slide and the turning patch against 1.37's frames at a known sim time; 34 ms per frame over the pool) |
| m3.10 | The game on its reconstructed object database (critical path step 1: object system, properties, links, traits, `dbfile`, difficulty) — done 2026-11-11 on the PowerBook (m3.3 positions unchanged against the old reader, same frame times; database load 6.1 s, polish) |
| m3.11 | The player through the reconstructed input binder (critical path step 2.1: `.bnd` bindings, keyboard turning, mouse look, lookcenter, crouch, creep) — done 2026-11-12 on the PowerBook |
| m3.12 | The game mode through the reconstructed loop (critical path step 2.2a: 1.37's Base and Game mode lists, their clients, sim manager, sim time, sim state) — done 2026-11-12 on the PowerBook (m3.11, m3.3 and m4.3 with the same positions, pictures and frame times as before) |
| m3.13 | The game through 1.37's startup chain and mission loop (critical path step 2.2b: `WinMain`, `_AppMain`, `AppCreateObjects`/`AppInit`/`AppExit`, `AppMain`, `drkmislp`; panels as stand-in modes) — done 2026-11-12 on the PowerBook (main menu → briefing → loading → game mode; m3.11, m3.3, m4.3 unchanged) |
| m3.14 | The player object, its position and its camera (critical path step 2.2.3, first part: `objpos`, `PlayerCreate` from the player factory, `camera.c`, Dark's player hooks) — done 2026-11-28 on the PowerBook (m3.11, m3.12, m3.3, m4.3 unchanged) |
| m4.x | Training mission on RAVE (PowerBook), frame times against software — m4.1 done 2026-11-12 on the PowerBook (world, lightmaps, sky, objects next to thiefref in Direct3D mode; 32–34 ms per frame against 42–48 ms in software; 640x480, 800x600, 1024x768 in both renderers); m4.2 done 2026-11-12 on the PowerBook (water surfaces and the underwater tint against thiefref in Direct3D mode; HUD in RAVE mode open); m4.3 done 2026-11-12 on the PowerBook (switching software/RAVE while playing, `ppc_renderer`, Ctrl+Option+R) |
| m5.x | Training playable step by step (doors, keys, weapons, light gem), then missions |

## Phases

| Phase | Content | Exit criterion |
|---|---|---|
| 0 | **Foundations.** **Milestones m0.1 (code map, done), m0.2 (reference, done), m0.3 (RAVE probe, done 2026-11-07 on the PowerBook), m0.4 (world rep viewer, done).** Repo, skills (copied/adapted from Siedler: `thief-re`, `thief-build`, `thiefref`, `mac-hw-test`, `os9-emu`, `thief-profile`), MCPs. CodeView NB11 importer → Ghidra project + `functions.csv` for DromEd 1.37 and the OSMs; tag game vs. editor modules; library code (MSVC CRT, DirectX GUIDs, zlib) dropped from the work list. thiefref: OldDark under Proton with the German main menu and the training mission in software and D3D mode (m0.2 done). Format inventory (CRF, TagFile, `.bin`, motions). RAVE probe on the PowerBook: CLUT8 textures, OpenGL blend, fog, texture memory. Ask the owner for the retail 1.37 `THIEF.EXE`. | thiefref runs the training mission in both modes; module map complete; RAVE capabilities known on the PowerBook |
| 1 | **Platform layer + host build** from Siedler4-PPC: Win32 subset, DirectDraw 8/16-bit, timers, CRF/zip reader, DirectSound on the Sound Manager with IMA ADPCM, keyboard/mouse (window messages; DirectInput is joystick-only), autotest, profiler, host build, emulator tools. Reconstructed: namedres read path, `pcx`, `imaadpcm`, lgalloc. **Closed 2026-11-08 with m1.2**; the remaining tech libraries moved to Phase 2. | m1.x: app starts on the PowerBook, shows an interface PCX with the game palette, plays a speech sample — met (m1.1, m1.2) |
| 2 | **Front end.** Reconstruct the startup's tech libraries (`appcore`, `config`/`cfg` with `*.cfg` and `.bnd`, `res`, the rest of `namedres`, `dispdev`, `dev2d`/`g2`) and the real startup chain, replacing the stand-in WinMain. Main menu, options, mission briefings' still parts, load/save screens, books/strings (German), Indeo 5 movies (intro, briefings). **Closed 2026-11-08 by the owner's decision**, after the config startup (config/cfg, hash tables, datapath, pickgame, the config part of `CoreEngineCreateObjects`) and the way into the training (owner's request the same day): Indeo 5 movies (intro, briefings) through the platform player, `MoviePlaySynchronous`, the mission loop's first states in the stand-in startup, and a stand-in main menu and New Game screen drawn from the original resources (m2.1). Still missing (docs/todo.md Phase 2 "Open" and Phase 6): the reconstructed front end (loop modes, `drkmenu`/`drkpanl`, gadget/ui, font library, panel styles, cursor, the other menu screens, book mode, sound around movies). The remaining startup tech libraries moved to Phase 3. | Main menu and intro movie match thiefref — met with a stand-in menu (m2.1: NEWGAME screen differs in 0.07 % of the pixels); the reconstructed front end in Phase 6 |
| 3 | **World loading + software renderer.** The startup tech libraries the world and the screen need (resource manager `res`/`namedres`, `appcore`, `dispdev`, `dev2d`/`g2`, the real startup chain; moved from Phase 2). TagFile/`.mis` loading, world rep (`wr*`), portal software renderer (8-bit, surface cache, light tables, sky, water), objects (`md` models, `rendobj`), camera; walk through the training mission without AI. | Training mission renders like thiefref software mode (QEMU + PowerBook) |
| 4 | **RAVE renderer.** `lgd3d` on RAVE (fans, palettized or 16-bit textures, two-pass lightmaps, alpha, fog, z), `porthw`/`ptdrawhw`; measured against software on the same scenes. | Training mission on the PowerBook in RAVE mode matches thiefref D3D mode; frame times measured |
| 5 | **Simulation.** Physics, player movement, AI (guards, senses, pathfinding), sound propagation, script services + reconstructed OSMs, inventory, HUD, objectives. | Training mission playable start to finish, then missions 2–3 |
| 6 | **Full content + saves.** All missions incl. Gold missions, save/load compatible with OldDark Windows saves, cut scenes, credits. The front end moved from Phase 2: the reconstructed main menu and New Game screen (replacing the m2.1 stand-in), options, briefings' still parts, load/save screens, books, credits, cut scenes. | Campaign completed once; a Windows save loads |
| 7 | **Performance.** Target-machine tuning (texture mapper in PPC-friendly C, surface cache, model rendering, sound mixing), decide minimum Mac and default renderer. DingusPPC 8.6 check. | Playable frame rate on the PowerBook in both modes; minimum Mac confirmed |
| 8 | **English** (needs English data; German GOG install only has `german/`) and polish. | — |

## Risks

- **Size.** DromEd 1.37 has ~13.5k public names including editor and
  System Shock 2 (`shk*`) modules linked into the shared code base; the
  game part is smaller but still larger than Siedler's S4_Main. The
  debug info makes progress measurable from day one.
- **Software renderer speed** on a G3 without the original's assembler:
  8-bit portal renderer at 640x480 is the baseline (the original targeted
  the same pixel rate on a P166); lower resolutions as an option.
- **RAVE on the Rage LT Pro:** palettized textures, multiplicative blend
  and fog are untested; fallbacks are 16-bit textures and the software
  lightmap path (surface cache uploaded as textures, like Thief's own
  `lgd3d_set_light_map_method` alternatives).
- **OSM scripts** are separate DLLs with their own copy of library code;
  only the script classes are reconstructed.
- **Retail vs. editor build** differences (`#ifdef EDITOR`): if the retail
  exe is not available, behaviour is checked against thiefref running
  DromEd's game mode.
- **Copyright:** no game code or data in the repository; reconstructed
  code is original work; data is loaded from the user's installation.
