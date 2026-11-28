# Findings

## Inventory of `game_data/` (2026-11-07)

German GOG installation with NewDark 1.27 on top (`install.cfg`:
`language german`, `resname_base .\patches+.\res`, `movie_path .\movies`).
962 MB including editors and community tools.

### Executables

| File | Build | Notes |
|---|---|---|
| `THIEF.EXE` | PE32, 2019-06-15, MSVC 9 (`MSVCR90`) | NewDark 1.27. Loads `d3d9.dll`/`d3dx9_43.dll` dynamically ("Unable to locate or load d3d9.dll"), DirectSound or OpenAL (`openal32.dll`, `wrap_oal.dll`), `fmsel.dll`, `lgvid.dll` (ffmpeg movies). Prints `SIMD: SSE=%d , 3DNow=%d , MMX=%d`. No software renderer. |
| `tools/OldDark Installs/Thief1 Gold 1.37 Dromed/Dromed.exe` | PE32, 1999-09-23 | OldDark 1.37 editor build. Imports only comdlg32, comctl32, kernel32, user32, gdi32, winmm, ole32, advapi32; `ddraw.dll`, `dsound.dll`, `dinput.dll`, `a3d.dll` loaded dynamically. Sections: `.text` 0x268670, `lgalloc` (code) 0x35B0, `.rdata`, `.data` 0x112400, `lgalloc_`. |
| `tools/OldDark Installs/Thief1 1.33 Dromed/Dromed.exe` | PE32, 1999-01-19 | Thief 1 1.33 editor, same layout. |
| `*.osm` | PE32 DLLs, 1999-09-26/29 | Script modules; imports kernel32/user32 only; Misc + FPO debug entries (no CodeView). `convict.osm` identical in size to the OldDark folder's copy. |

### CodeView debug info in DromEd 1.37

Debug directory at RVA 0x26E3C0: Misc (0x110), FPO (0x62180 bytes),
CodeView at file offset 0x410A90, 0x336EEC bytes, signature `NB11`.

Subsections: 1792 `sstModule`, 1179 `sstSrcModule` (line numbers),
268 `sstAlignSym`, `sstGlobalPub` 1.7 MB, `sstGlobalTypes` 124 bytes
(no type records), `sstFileIndex`, `sstLibraries`, `sstSegMap`.
About 13.5k decorated names in the file.

Module paths: game code `r:\prj\campatch\skup\campatch\obj\win32\v50\a611\src\opt\*.obj`
(~800 modules, including ~93 System Shock 2 `shk*` modules of the shared
code base), tech libraries `x:\prj\tech\libsrc\<lib>\...\opt\*.obj`
(dev2d 89, g2 81, namedres 43, r3d 32, input 18, lg 16, …), MSVC CRT
(`intel\mt_obj`), import stubs.

Renderer modules found by name:

- Software: `portal`, `portdraw`, `portsurf`, `ptsurf`, `ptsurf16`,
  `pt_clut`, `pt_mem`, `ptmap`, `ptmap_8`, `ptmap_n`, `ptmapper`,
  `ptpersp`, `ptlinear`, `ptfloat`, `pt_duv`, `pt_map`, `pt_main`,
  `pt_grad`, `portsky`, `portwatr`, `portclip`, `portlit`, `portbg`;
  2D: `fl8*`, `gen*`, `f16*`, `rsdblt8/16`, `tm*` (texture mapper setup).
- Hardware: `lgd3d_g`, `d6Prim_s`, `d6Render`, `d6Frame`, `d6Sts_s`,
  `d6Intfc`, `d6Enum`, `porthw`, `ptdrawhw`.

### Direct3D use (OldDark)

- Interfaces: `IDirect3D3`, `IDirect3DDevice3`, `IDirect3DViewport3`,
  `IDirect3DMaterial3` (background) — Direct3D 6.
- Vertices: `cD6Primitives::ReservePolySlots` returns `D3DTLVERTEX*`;
  primitives are triangle fans (`lgd3d_trifan`, `TrifanMTD`,
  `LitTrifanMTD`, `g2TrifanMTD`), points, lines; input `r3s_point`
  (screen space from `r3d`) and `LGD3D_tex_coord`.
- States: `lgd3d_blend_normal/trans/multiply`, `set_alpha`,
  `set_chromakey`, `set_z*`, `set_zbias`, `set_texture_level`,
  `enable_palette`/`set_pal_slot` (palettized textures), fog.
- Lightmaps: `_draw_surface_multitexture` when `g_multitexture`
  ("multitexture unavailable." otherwise), `_draw_region_lightmap_only`
  second pass, `lgd3d_set_light_map_method`.
- Error text: "Direct3D device does not support 8 bit palettized or 15
  or 16 bit RGB textures".
- No Glide, no OpenGL strings in DromEd 1.33/1.37 or the OSMs.

### Data

- `res/*.crf`: zip. `snd.crf` 181 MB, 4543 entries, all **stored**;
  `fam.crf` (textures) Deflate, PCX + GIF; `obj.crf`/`mesh.crf` `.bin`
  models; `intrface.crf`, `strings.crf`, `books.crf` only `german/`.
- Sound sample: RIFF WAVE, IMA ADPCM (MS), mono, 22050 Hz.
- Movies: AVI, Indeo 5 (`IV50`) 320x240 15 fps + PCM u8 stereo 22050 Hz
  (intro, briefings B01–B18, cut scenes CS06/11/14, credits, death,
  success).
- `miss*.mis`, `dark.gam`: LG tag files (header `xx xx xx xx 00 00 00 00
  01 00 00 00 …`); `.mis.dml` files are NewDark DML patches.

### GOG launcher (`/home/brk/Games/Heroic/Thief/Launcher.exe`, checked 2026-11-07)

Qt launcher (2026-06-26) that only picks the **edition**: "Thief The Dark
Project" ("original edition ... original levels and item placement") or
"Thief Gold" ("expanded edition"). Both play tasks in
`goggame-1207658997.info` start `THIEF.EXE` in their own folder, and both
are the same NewDark 1.27 file (MD5 5dfbbe86d803ebf38b720b9dfd8fd000, same
as `game_data/THIEF.EXE`). No OldDark game exe anywhere in the GOG install;
the only OldDark binaries are the DromEd builds under `tools/OldDark
Installs`. The TDP folder holds the original Thief 1 mission set (possible
extra content later).

## Symbols and Ghidra (2026-11-07, m0.1)

- `tools/cv4_symbols.py` parses NB11: `sstModule` gives each module's code
  contributions (segment, offset, size), `sstSrcModule` the source files
  and line tables, `sstGlobalPub` the publics as `S_PUB32` records type
  0x1009 (type index 4 bytes, offset 4, segment 2, length-prefixed name).
  Segment 1 = `.text` (0x401000), 2 = `lgalloc` (0x66A000).
- 15,000 code symbols; by category: game 9179 functions / 1575 KB, tech
  3462 / 534 KB, Shock 1234 / 154 KB, editor (name heuristic) 730 /
  144 KB, MSVC runtime 390 / 71 KB.
- Ghidra 12.1.2 with the names applied before analysis: 16,210 functions.
  The decompiler shows the source file of each function from the line
  tables (`/* START-> r:\prj\campatch\skup\campatch\src\scrnmode.cpp */`).

## Windows reference: OldDark under Proton (2026-11-07, m0.2)

- DromEd 1.37 runs under GE-Proton 11-11 (wined3d) on Xvfb without DDFix.
  The copy must not contain NewDark's `dinput.dll`, `THIEF.EXE`/`DromEd.exe`,
  `darkdlgs.dll` or `patches/` (2012–2015 NewDark assets); `install.cfg`
  without `patches`.
- DromEd commands at start: `Dromed.cfg` `edit_script_StartUp
  .\cmds\StartUp.cmd`. `main_menu` opens the game's front end
  (`SwitchToMainMenuMode`, `drkmenu.cpp`); `load_file miss1.mis` +
  `game_mode` start a mission in game mode.
- Front end → mission crashes DromEd: assert "LGadDestroyBox: Cannot
  erase an inactive gadget!" (gadget.c line 953), then an access violation
  in `region_destroy` (0x005FB371, tech `region.obj`). Not investigated;
  the reference starts missions directly.
- Renderer selection `ScrnModeGetConfig` (`scrnmode.cpp`): config
  `<prefix>screen_size`, `screen_depth`, `screen_flags`, `full_screen`,
  `hardware` (prefix `game_`). `game_hardware 1` sets flags | 0xD,
  `0` clears bit 2; without the variable the default keeps hardware on.
- Hardware mode: 3.7 M `IDirect3DDevice3` calls in 45 s (wine ddraw trace);
  software mode only initialises Direct3D. Software picture: point
  sampled, own light tables; D3D: filtered.
- D3D mode under wined3d: the locked door (keyhole) at the training
  start is missing; software shows it. Open.
- DromEd's software renderer for the editor needs 16-bit
  (`edit_screen_depth 16`, Dromed.cfg comment).

## RAVE on the PowerBook (2026-11-07, m0.3)

- Engines: "ATI 3DRage QD3D Rave Engine" (vendor 1, id 4, texture memory
  6,731,776; optional 0x3F07F2BE, optional2 0x1FD8, fast 0x3FDF) and
  "Apple Software" (vendor 0, optional 0x3005E003, nothing fast).
- ATI optional: Texture, TextureHQ, TextureColor, Blend, BlendAlpha,
  ZSorted, OpenGL, BoundToDevice, CL4, CL8, BufferComposite, NoDither,
  FogAlpha, FogDepth, Access{Texture,Bitmap,DrawBuffer,ZBuffer},
  Clear{DrawBuffer,ZBuffer}; optional2 Busy, SwapBuffers, NonRelocatable,
  NoCopy, PriorityBits, FlipOrigin, BitmapScale, DrawContextScale. The fast
  mask lists MultiTextures, the optional mask does not: treat as no
  multi-texturing.
- QATextureNew ok for CL8 (with `QAColorTableNew(kQAColorTable_CL8_RGB32)`
  + `QATextureBindColorTable`), RGB16, ARGB16, ARGB16_4444.
- `kQABlend_OpenGL` with `kQATagGL_BlendSrc/Dst` takes the GL enum values
  (DST_COLOR 0x0306, ZERO 0, SRC_ALPHA 0x0302, ONE_MINUS_SRC_ALPHA 0x0303).
- Linear fog: `kQATag_FogStart/End` are in w (1/invW), not in z.
- 640x480 double-buffered draw context; draw buffer RGB555 (pixel type 2),
  rowBytes 1280; the four scenes took 1 tick to draw.

## Mission data: world rep (2026-11-07, m0.4)

- Tag files: header with TOC offset, version 0.1, 0xDEADBEEF at 0x10C;
  chunks with a 24-byte header (name, version, zero). `re/formats/tagfile.md`.
- `WR` v0.23 is loaded by a static function at 0x0045DA90 (size word,
  `ReadWR`, `ReadWriteLight`, `load_csg_internal_database`), then
  `texture_Load`. The CSG part is editor data the game does not need.
  `tools/wrread.py` reads all 17 missions byte-exact. `re/formats/wr.md`.
- `miss1.mis`: 1104 cells, 11,759 polygons (6067 drawn, 5700 portals),
  76 texture ids, 327 KB of 8-bit lightmaps, 3512 BSP nodes, 139 static
  lights, 904 CSG brushes.
- Texture/lightmap coordinates from `draw_surface_texture_only` /
  `draw_surface_lightmap_only` (`ptdrawhw.c`): tex axes with
  non-orthogonal correction, `u_base/4096`, 64 texels per unit, lightmap 4
  texels per unit; `two_to_n` table at 0x006EC39C. Animated lights have
  their own lightmaps, added on top of the static one.
- Start point: source of the `L$PlayerFac` link, position from
  `P$Position` (22-byte entries: position, cell, hint, bank/pitch/heading
  in 1/65536 turns).
- Host viewer (`tools/wrview.py`) reproduces the thiefref start view of the
  training mission apart from objects (door, torches).

## OSM script modules (2026-11-07)

- Ghidra imports of all 16 `.osm` (PE DLLs, base 0x10000000) next to
  Dromed.exe. No CodeView; the decorated names come from the export
  table and many fail Ghidra's label check (`?`/`@` characters) but stay
  in the PE symbol list. Classes such as `cScr_DeployRope`,
  `cScriptClassInstaller` instances (`g_TrapReleaseInstaller`), string
  names `FrobInvBegin`, `Hammerite`, `..\Books\`.

## Startup and resource files (2026-11-07, Phase 1 / m1.1)

- Startup chain: `WinMain` (`entrywin.cpp`, 0x00652A60) splits the
  command line and calls `_AppMain` (appcore, 0x005DB5E0): application
  aggregate, `AppCreateObjects`, `AppInit`, then the app's own
  `_AppMain`. In DromEd these are `initedit.cpp` (editor); both call
  `CoreEngineCreateObjects` (`init.cpp`, 0x0041C5A0: config from files and
  command line, then about 40 aggregate members: application, display
  device, game shell, script manager, gr2d, resource systems, loop
  manager, UI, r3d, portal, input, properties/links/traits/objects, AI,
  movie player, sim, quests, strings, voice-over, campaign, input binder,
  async read queue, shared cache) and `CoreEngineAppInit` (0x0041CBE0:
  screen mode from config, dispatch init, input binder).
- `.crf` reading (namedres): `cZipStorage` (0x0064BEF0) reads the end
  record at file size − 22 (no archive comment allowed), then every
  central directory entry; folders become `cZipSubstorage` objects found
  through `GetSubstorage("a\b")`. `cZipStream::Open` reads the whole
  entry into memory (stored: plain read; Deflate: `ZInflateStreamToMem`,
  raw inflate with zlib 1.1.2 and a 64 KB input buffer; implode through a
  dynamic explode routine). Streams are COM-style `IStoreStream`
  (SetPos 0x1C, Read 0x2C, GetSize 0x28; `storeapi.h`).
- Who creates a `cZipStorage` (2026-11-28): only
  `cZipStorageFactory::CreateStore` (0x00645AA0). It asserts its parent
  (`"cZipStorageFactory: no parent!"`), opens the `.crf` through the
  parent store (`IStore` vtable +0x30, `OpenStream(name, 0)`), wraps the
  name in a string and constructs `cZipStorage(parent, stream, name)`,
  then QIs the parent for the store hierarchy (`"Couldn't QI a
  StoreHierarchy!"`). The parent is always the directory storage of the
  store manager, so in the original a zip storage never has a NULL
  parent. The port's stand-in `StandInOpenArchive`
  (`Dark/UnportedPanels.cpp`) passes NULL and the constructor's check
  logs `Assertion Failure: Creating zip storage without parent` once per
  opened archive (seen on the PowerBook for `intrface.crf`, run
  20261128-094011). Harmless meanwhile: without a parent the full path
  is just the file path given, and nothing walks `GetParent()` yet.
- `pcx.cpp`: 8-bit (1 plane) or 24-bit (3 planes) RLE PCX, version 5,
  origin 0,0; the bitmap header and pixels in one block from the
  resource's allocator; palette = 768 bytes behind a 0x0C marker at size −
  0x301.
- `snd.crf` `Garrett/German/` (286 files): `GARM<mm><nn>` are mission
  lines, `GAR<nnn>` general remarks, `GARC*` cut scenes; `garstrn`,
  `garclim`, `garcoug`, `gardie`, `garoof_`, `gargrun`, ... are noises
  (strain, climbing, coughing, death, hits), not speech (`garstrn1.wav`
  is a strain noise, 2026-11-08). `GAR003.WAV`: *"Die ist abgeschlossen.
  Vielleicht bekomme ich sie mit dem Dietrich auf. Bestimmt aber mit dem
  passenden Schlüssel."*
- `imaadpcm.cpp`: standard IMA ADPCM, low nibble first, 4-byte block
  header; the state packs into 32 bits for partial block decodes.
- `grs_bitmap` (dev2d): bits, type (2 flat8, 3 flat16, 5 flat24), align
  (palette index), flags, w, h, row, wlog, hlog — 16 bytes.
- PowerBook: opening `snd.crf` (4543 entries, 181 MB, all stored) took
  ~4.2 s in the debug build of m1.1. Measured split (2026-11-08):
  `cFileStream` seeks before and `ftell`s after every read, and every
  seek through Retro68's newlib was a File Manager call; with that gone
  (own 16 KB read cache, `filestrm.cpp`) still 1.6 s, nearly all in
  Retro68's `malloc` (one `NewPtr` per block, slow with thousands of
  blocks in the heap: three blocks per directory entry). With lgalloc
  in place: **255 ms**; `intrface.crf` 58 ms. Name lookup (linked lists
  instead of the original hash sets) costs ~170 ms of it.

## Allocator: lgalloc (2026-11-08)

- `main.obj` contains `allocovr.h`: the CRT's `malloc`, `free`,
  `realloc`, `calloc`, `_msize`, `_heap_init` (0x0066A010 ..) all go to
  `g_pMalloc`; `operator new`/`delete` call `malloc`/`free`. So every
  allocation of the game is lgalloc's.
- `HeapInit` (memcore, 0x0066A470) builds a chain from `lg.ini`
  `[Allocator]` (UseExternal 0, Heap 1, MultiPool 1, Timings 0, Debug 2 →
  off). The shipped `lg.ini` has no such section, so the chain is
  `cPrimaryMalloc` (cap 32 MB, page function, peak) → `cMultiPool` →
  `cHeap` → `cStdAlloc` (a Win32 `HeapCreate` heap).
- `cMultiPool`: requests up to 1 KB from 256 table entries (one per 4
  bytes); one pool per entry up to 64 bytes, then pools cover 8, 16, 32,
  64, 128 bytes. Each block has a 4-byte size header (user blocks are
  4-byte aligned). `cPoolAllocator` threads ~2 KB blocks
  (0x800 / element size elements) from `cPoolCore`, a bump allocator in
  64 MB of reserved address space that is never freed.
- `cHeap`: first fit on core blocks of at least 0x22000 bytes; 16-byte
  headers (size, previous block, magic 0x2D3F98A1 free / 0x98A12D3F
  used); requests below 32 KB get 1/16 slack; a split needs more than
  1 KB left over. `Realloc` frees the old block even when the new
  allocation failed; `DoMinimize` does not decrement the free core count
  (both kept).

## DirectX use and the 8-bit display (2026-11-08, m1.2)

- Dromed.exe imports no DirectX DLL statically: `ddraw.dll`
  (`LoadDirectDraw`, dispdev `dddynf`), `dinput.dll` (`LoadDirectInput`,
  input `inpdynf`) and `dsound.dll` are loaded at run time through
  `cDynFunc` wrappers.
- DirectInput serves only joysticks (`cJoystick::Init(IDirectInputDevice
  *)`, `joystick.cpp`); the keyboard queue (`kbsys.cpp`, `kb_add_event`)
  and the mouse (`mousesys.cpp`) are fed from window messages.
- Port: DirectDraw keeps 8-bit surfaces as palette indices; an 8-bit
  primary is converted into the shell's RGB555 window buffer through its
  palette when presented, only in the changed rectangles (all of it after
  a palette change). On the PowerBook the 8-bit MAIN.PCX is
  pixel-identical to m1.1's 16-bit conversion.

## darkengine source tree vs. DromEd 1.37 (2026-11-08)

- Repository `dima424658/darkengine` @ e876a44 (2026-11-05), 4653 files;
  historical `src/` (game, `src\opt` counterpart) and `libsrc/` (tech
  libs), `$Header` lines from the Thief 2 RCS tree (e.g. `version.c` 1.24,
  2000-03-27). Background: plan.md "Source reference: darkengine".
- Module coverage (1355 DromEd modules with code, matched by file name):
  1082 have a source file. By code size: game 1.60 MB of 1.61 MB, editor
  148 KB (all), Shock 157 KB, tech 384 KB of 546 KB. Missing tech: the
  D3D6 `lgd3d` (`d6Sts_s` 32 KB, `d6Prim_s` 15 KB, `d6Frame`, `d6Intfc`,
  `lgd3d_g`), the Win32 display/shell (`wddmode`, `wdispdd`, `wdisp`,
  `wdispgdi`, `wgshell`, `wappcore`), `dsample`/`dmixer`, `actmovie`, the
  zlib `inf*`, `filespec`/`filepath`/`fnamutil`, `stdres`, `texmgr`;
  CRT (73 KB) none.
- Cross-check: `libsrc/lgalloc/heap.h`/`heap.cpp` agree with our RE of
  `cHeap` (magics 0x2D3F98A1/0x98A12D3F, minimum core 0x22000).
- `Rand250` (`rand.obj`, 1.37) does not exist in the tree: Thief 1-only
  code is missing, so absence in the tree proves nothing.

## Config startup (2026-11-08, Phase 2)

- `CoreEngineCreateObjects` (init.cpp 0x0041C5A0) starts with the config:
  `config_init`; `cam.cfg` with priority 6 (`app_read_cfg` 0x0041C9E0);
  `pick_game` (0x0041CB00): `AppSelectGame(game)`, `prog.cfg`, then
  `<game>.cfg` (`dark.cfg`) through `include_path`; then
  `process_config_includes("include_")` and (DromEd only)
  `("editor_include_")`; then the command line; `atexit(AppShutdownConfig)`
  rewrites `cam.cfg` at exit (`write_func` 0x0041CD30: variables from
  cam.cfg or without a file of origin; the writable table at 0x007B4AD0
  is empty).
- `config_load` reads with priority 0xFFFFFFFE, the command line sets
  0xFFFFFFFF; priority 0 (transient) and 0xFFFFFFFF are never written.
  `AppSelectGame` (pickgame.cpp 0x00436770) copies every `dark_<var>` to a
  transient `<var>` (so `dark_include_install_cfg` becomes an
  `include_` variable), defines `dark`, and calls `CreateDark` from the
  game table (0x00696838: dark, shock, default dark).
- Element: name 51 bytes, value 80 (79 characters), priority, file
  record (refcounted name). Quirks kept: `config_get_value` with
  `*cnt <= 0` returns no values; `"3 ,4"` yields an empty token (0)
  between 3 and 4; the temporary file of `config_write_file` is the name
  with its first character replaced by `_` (`_am.cfg`).
  Changed: `config_write_file` drops the rewritten variables' file
  references (via `config_unset`) although the table it restores still
  uses them; the port only removes them from the table.
- `dstruct` hash tables: open addressing, prime sizes (trial division up
  to 900, else a Fermat test with 30 `rand()` witnesses), probe step
  2^(hash mod log2 size), grow at > 80 %. `HashString`/`HashStringCaseless`
  are two interleaved Pearson hashes over a 256-entry permutation table in
  .data (0x00790978) that no generator reproduces; the port uses its own
  permutation. Lookups are unaffected; only iteration order differs.
- The GOG `install.cfg` is NewDark's (`resname_base .\patches+.\res`,
  NewDark archives in `patches/` that lack e.g. MAIN.PCX in their
  `intrface.crf`), and `cam.cfg` carries NewDark display settings. The
  port's game root gets OldDark configs like thiefref's
  (`tools/port_cfg.sh`: install.cfg, cam.cfg, user.cfg; dark.cfg is the
  user's); `patches/` is left out.
- PowerBook: the config part of the startup takes 15 ms (host 1 ms).

## Movies and the mission loop's first states (2026-11-08, Phase 2)

- Movies: `movies/*.AVI`, Indeo 5 (`IV50`) 320x240 at 15 fps, PCM u8
  stereo 22050 Hz (INTRO.AVI 1778 frames, B01.AVI 1457). Path:
  `drkmislp` `PushMovieOrBookMode` (0x00591D10) formats `"%s.avi"` and
  calls `panltool` `MoviePanel` (0x004BE9F0): nothing if `no_movies` is
  set, else `find_file_in_config_path(..., "movie_path")` and a pushed
  movie loop mode whose client (`cMovieClient::ReceiveMessage`) closes
  SFX, calls `movie.cpp` `MoviePlaySynchronous` (0x00423B10) and reopens
  SFX. Without a movie the book mode with `<name>_text_bg` (or
  `default_text_bg`) is pushed instead. `MoviePlaySynchronous` opens the
  application's `IMoviePlayer1` (actmovie) into the canvas rectangle
  0,0,640,480 and plays it skippable.
- `cMissionLoopClient::OnFrame` (0x00591440) state 1: the intro unless
  `skip_intro`; then `skip_intro` is set (empty string value) unless
  `always_play_intro`. State 5: `LoadFlags` reads field `flags` of
  `miss_<n>` in the string resource `missflag` through the struct desc
  tools (flag names `skip`, `no_briefing`, `no_loadout`, `cutscene`,
  `end` = bits 0..4), `LoadNextMission` reads `miss_<n>_next`. State 6:
  `PushBriefingMovieMode` "B%02d" unless `no_briefing`. Training
  (`miss_1`): `no_loadout`, so the briefing B01 plays.
- Port: `Platform/thief_movie.cpp` (avi.c, FFmpeg 4.3's Indeo 5 decoder,
  YUV 4:1:0 to RGB555/565 doubled into the 8-bit primary's 16-bit
  shadow, Sound Manager channel). PowerBook (debug build): intro 421 of
  466 frames shown in 31 s (44 dropped), B01 285 of 311; the sound plays
  correctly (checked by ear by the owner). The movie and the menus run
  on a 16-bit screen (see "Main menu and New Game panels").

## Main menu and New Game panels (2026-11-08, m2.1)

- `cDarkPanel::InitUI` (0x0059BEE0): the panel's style starts from the
  default at 0x00780A40 and takes `panel_color_*` and `<panel>_color_*`
  from the config (`uiGameLoadStyleColors`: 14 colours `color_fg` ...
  `color_bevel_dark`, three values each, stored 0x01BBGGRR) and the fonts
  from `[<language>_]<panel>font_normal`/`font_title` (none set in the
  shipped cfg files); the button rectangles come from `<name>R.BIN`
  (`FetchUIRects`), the strings from the panel's string file
  (`FetchUIString`); `rect_<n>` in the config can reorder rectangles.
- Resources in `intrface.crf`: MAIN.PCX and NEWGAME.PCX (640x480, each
  its own palette), MAINR.BIN (6 rectangles) and NEWGAMER.BIN (8), 16-bit
  little-endian left, top, right, bottom; `german\MAIN.STR`,
  `german\NEWGAME.STR` (code page 437: 0x9A Ü, 0x81 ü); MAINM.STR lists
  the main menu animations (`maina 17,69 12.1 r`, `mainb 60,151 15.3 r`,
  `mainc 491,174 11.0 l`, `main 172,26 8.0 l`; frames `<anim>_<n>.PCX`,
  the logo `german\Main_1.pcx` is one frame); MAINA.STR only holds the
  asynchronous movie position 172,26.
- Fonts (`.FON`, font library `font_setup` 0x005EADF0): type at 0
  (1 = 8-bit anti-aliased, 0xCCCC = mono, else 1 bit per pixel with
  offsets in bits), first/last character at 0x24/0x26, offset of the
  x table at 0x48 and of the bitmap at 0x4C, row bytes and height at
  0x50/0x52, x table at 0x54 (last - first + 2 entries). FONTAA* are
  type 1 with coverage values 0..15; `font_setup` gives them
  `flat16_flat8_tluc16_ubitmap`, a 16-bit canvas blitter.
- The menus are 16-bit: thiefref's text colours (normal 57,150,16,
  hovered 148,255,82, selected 255,255,66) are not in either panel's
  palette. (The game mode's software renderer is 8-bit, see "DirectX use
  and the 8-bit display".)
- Pointer: CURSOR.PCX (20x20, index 0 transparent, tip at the top left)
  with its own palette (`cDarkPanel::CursorPalette` 0x0059C500 loads
  `cursor` as a palette from `intrface`).
- `cam.cfg` is rewritten at exit on the Mac too (`skip_intro` appears
  after the first run with the intro).

## World rep loading and test positions (2026-11-08, m3.1)

- Tag file reader (`tagfile.cpp` 0x00651590–0x00652330): the header must
  carry 0xDEADBEEF and a file version not newer than 0.1 (0x0069B9B0);
  the table of contents goes into a `cHashSet` keyed by the tag (101
  buckets, `HashString` of the label); `OpenBlock` refuses a block newer
  than the caller's version and returns the block's own. Writing
  (`TagFileWrite`) is not reconstructed yet.
- `cHashSetBase` (cpptools `hashset.cpp`): chained, bucket count from
  `NextPrime` (odd, not divisible by 3, 5, 7), resize to three times the
  items when there are more than twice as many as buckets. Vtable: 0x08
  IsEqual, 0x0C GetKey, 0x10 Hash, 0x14 CopyNode.
- WR chunk handler 0x0045DA90: only version 0.23 is accepted (WrVersion
  0x006B3990 and AcceptWrVersion 0x006B3998 are both 0.23). The arena
  for the world rep (0x0045D770) is reset to size 0 before each load, so
  every block comes from `operator new`.
- In-memory `PortalCell` (0x54 bytes) offsets in `Dark/wrdb.h`; the BSP
  node's first word carries the flags in its top byte (x86 byte +3:
  0x01 leaf, 0x04 plane reversed), the rest is the parent index.
  `ComputeCellForLocation` (0x00544E00): the location's hint, then the
  BSP walk (0x00544E90), each checked against all planes of the cell
  (inside: distance >= 0.0, 0x0068CEE0).
- Light tables: 0x300 static and 0x20 dynamic `mls_multi_light` records
  of 0x28 bytes (location, direction, brightness, inner, outer, radius:
  ten floats). `miss7.mis` has 8218 animated light/cell pairs, more than
  the 8192 of older Dark builds; the port keeps room for 16384.
- Cells: at most 6000 per mission (`miss9.mis`); the training has 1104.
  PowerBook: `miss1.mis` read in 294 ms, opened in 4 ms.
- Test positions: DromEd has `player_cam_save`/`player_cam_load` (camera
  file "%x %x %x %x %x %x": float bits of x, y, z, then bank, pitch,
  heading in 1/65536 turns; loading detaches the camera) and
  `move_game_camera x,y,z`; the console opens with ":" in game mode
  (Default.bnd). The player's eye is 1.8 above the object position
  (`PLAYER_HEAD_POS` in the source tree: half the height 6 minus the
  radius 1.2; measured in thiefref: object 3.8, eye 5.62 at `big_hall`).
  The training's start position (6.0) is in the air: the player falls to
  3.8 (eye 5.6).

## Software portal renderer and textures (2026-11-08, m3.2)

- Textures: `TXLIST` 1.0 is u32 block size, u32 texture count, u32 token
  count, 16-byte tokens ("fam", family names), then 20 bytes per
  texture: 4 one-based token numbers (0 ends) and a 16-byte name
  (texture 0 "null" has no tokens). `FAMILY` 1.0 is `blockHeader`
  (u32 size per entry 24, u32 count 18), the first entry the sky's name
  (`nsky` in miss1). Texture paths are `fam\<family>\<name>.pcx` in
  `fam.crf` (folders found case-insensitively through
  `GetSubstorage`). Texture PCX files carry DARKPAL's palette; every
  family's `full.pcx` (all the same in Thief Gold) is a warmer one, and
  the 16-bit surfaces are lit through the light table of the texture's
  palette slot (`grd_ltab816_list[texture->align]`).
- Sky (`portbg.c` background cube, `family_load_sky` 0x00410D10): texture
  ids 250-255 are the faces `<sky>t b e n w s`. East is +y, north -x,
  west -y, south +x. One u unit spans a face, mapped with the face's
  width. `nsky` has no bottom face. Polygons with texture 249 or without
  a texture show the cube. Matches thiefref in all directions.
- Texture mapping (`compute_tmapping`): anchor vertex − (u_base/4096)·u −
  (v_base/4096)·v. For a lit surface it also adds +(base_u/4)·u and
  +(base_v/4)·v. One u unit is 64 >> mip texels for every texture size,
  so the texel density is the same everywhere. A lightmap texel covers
  64 >> (mip+2) texels.
- Lit surfaces in 16 bits (`get_cached_surface` 0x00547550,
  `pt16_surfbuild_*` 0x005488F0-0x00548F90): the four corner bytes of a
  lightmap texel, interpolated down the rows and then across. Light row
  = (value << 5) >> 9 = lightmap / 16, in a 24-row table (`palmgr` 0x3000
  bytes: 16 dark rows colour × row / 15, 8 bright rows) of which the
  terrain uses rows 0-15. Lightmaps larger than 17 only warn in 1.37 (miss1
  has 40 and 50). A surface wider or higher than 240 pixels is not cached:
  the raw texture is drawn (the later "coarser mip" fix is not in 1.37).
- `compute_mip` (0x0054CFB0) in 1.37 is the slow variant (distance minus
  2·texture_mag·(1 − cos), foreshortening clamped to 0.6, premul = zoom ·
  width / 128 · 1.9, thresholds 1, 1/2, 1/4, 1/8). Zoom 1 is a 90-degree
  horizontal field of view; the port's pictures line up with thiefref's
  to the pixel.
- Traversal (`portal.c`): `examine_portals` counts each visible
  outgoing portal into its destination, unless the destination already
  points back. `select_next_region` takes an active cell with no
  unexplored entries. `add_region` unites clip regions and moves an
  explored cell back to the unexplored ones. The cells are drawn in
  reverse order. Backface test: the camera on the inside of the plane
  (distance > 0).
- Colours: thiefref's in-game pictures have at most about 256 colours
  each but 795 over seven views, and channel values (3, 4, 5, 6, ...) no
  RGB555/565 screen gives. The menus' 16-bit pictures match exactly.
  Neither the family palette nor DARKPAL, nor colour × row / 15 at full
  precision, explains them: the game mode is 8-bit and Wine converts
  its screen (m3.7, "Software game mode: 8 bits through DARKPAL").

## Objects: properties, models and lighting (2026-11-08, m3.3)

- **Properties and links.**
  - `P$<name>` chunks hold entries of (object s32, size u32, data).
  - Link chunks (`L$MetaProp`, `L$Contains`) hold 14-byte entries:
    id u32, source s32, destination s32, flavor u16.
  - `LD$MetaProp` starts with a u32 data size, then a priority s32 for
    each link.
  - Inheritance: the object's own value first, then its donors, highest
    priority first. Priority 0 is the archetype; positive priorities
    (metaproperties) sit above it.
  - `dark.gam` (named by the mission's `GAM_FILE` chunk) holds the
    archetypes, `miss1.mis` the concrete objects.
  - `L$Contains` destinations are in an inventory and are not drawn,
    such as the player's compass.
  - Render types: 0 normal, 1 not drawn, 2 unlit, 3 editor only.
- **Ambient light.** `RENDPARAMS` 1.0 has the palette name (16 bytes),
  then the ambient float at +0x10 (0.078 in miss1). This is checked in
  `setup_object_lighting` 0x00424D00.
- **Models.** See `re/formats/md.md`.
  - Most object textures use DARKPAL (876 of 1029). The 8-bit game
    mode shows the others' indices through DARKPAL as well, without a
    remap (m3.7).
  - Orientation (`mx_ang2mat`) is Rz(heading)·Ry(pitch)·Rx(bank), as
    columns, times the `P$Scale`.
  - Normals go through the inverse transpose.
- **Object lighting** (`setup_object_lighting`, mlight
  `ml_multi_set_lights_for_object` 0x00420B30):
  1. Start from the ambient. Add `ExtraLight`; if it is not additive,
     the object gets only that ambient.
  2. Take the lights of the cell the object is in (its `light_indices`
     list, entry 0 is the count). Each light must pass the radius test,
     the spotlight cone and a shadow ray through the portals
     (`PortalRaycast` 0x00546090, `location_sees_light`).
  3. Use at most 8 lights, until they reach 95 % of the total
     brightness. The 4 strongest within 3 radii are near lights; the
     rest are added to the ambient at half strength.
  4. A near light gives brightness / |d|² per vertex, times the dot
     product with the normal. A far light gives n · (dir × bright / d²).
  5. Clamp to 0..1, then add the material's `illum` × `SelfIllum`.
  6. The light row is i × 16 (`grd_light_table_size`).
- **Placement in the portal renderer.** Each object is drawn after the
  nearest of its visible cells, clipped to the union of those cells'
  regions. The port does not split objects.
  - An object's cells (its object references, `CellBinComputeFunc`
    0x0040D660) come from its world bounding box (`ObjGetWorldBBox`:
    the model's box turned into world space).
  - `PortalCellsInArea` (0x00545570) starts at the cell of the centre
    and follows each portal that `portal_crosses_bbox` (0x005453B0)
    accepts: the box straddles the portal's plane, and on no side of
    the box are all the portal's vertices outside.
  - A bounding sphere is not enough. The dummy's hatch in the archery
    yard lies under the grass; its sphere reaches the air above and drew
    it over the ground, its box does not (2026-11-10).
- **Sky with near-zero edges.** The octagon clip of a polygon can leave
  vertices that differ only by rounding. The background cube's faces are
  clipped with the sky polygon's edges as half-planes, so such an edge
  needs to be skipped, or it cuts a wedge with an arbitrary direction out
  of a face (black shards in the sky, 2026-11-10).
- **zlib.** The original links zlib 1.1.2; the port has 1.1.3. Its raw
  inflate (window bits −15) reads one byte past the end of the stream.
  - For `targetb.bin` and `compass2.bin` in `obj.crf`, this returns
    Z_BUF_ERROR at the end although the output is complete.
  - The port appends a zero byte after the last chunk, as minizip does.
  - It is not known whether DromEd asserts there too.

## Creature meshes, poses and motions (2026-11-10, m3.4)

- **Meshes** (`mesh.crf`, "LGMM", mm library; format in
  `re/formats/mm.md`): the training mission's creatures use `expkeep`
  (three keepers), `mguard` (one guard) and `rope` (two ropes). All are
  version 1 meshes; the textures are GIFs in the archive's `txt16\`.
  Vertices are stored in the space of their segment's joint.
- **Poses.** `CRET_SYSTEM` (version 9 in `miss1.mis`) keeps every
  creature's torso and limb lengths and the multiped's save buffer (the
  relative joint orientations). Applying them as `mp_read_multiped`
  (0x00612E60) does gives the joints; the root (butt) sits at the
  object's position (`MoveButt` 0x0053D7E0).
  - All six creatures in `miss1.mis` are saved in the rest pose: every
    joint quaternion is the identity, only the root is turned, and the
    motion lists are empty. The arms are spread.
  - In the reference, the keeper in the cross room stands with its arms
    down: the AI starts its idle motion as the game begins.
- **Motions** (format in `re/formats/motion.md`): `motiondb.bin` (block
  "MotDBase" 1.8) holds the motion set (554 motions), 113 tags, 9 actor
  types, the tag trees and 457 schemas. The capture data is
  `<name>_.mc` in `res/motions.crf`.
  - The idle motion: the humanoid tree (actor type 0) matched with the
    tag `Stand` (value 0) gives the idle schema, three motions starting
    with `BH111o48` (see "Idle motion choice"). The community's motion
    schema sources (`.mos`) agree.
  - The port plays the idle schema from the mission's start for the four
    humanoids (`StandInAnimateCreatures`, a stand-in for the AI motor);
    ropes have no motion. A creature in view is posed again each frame.
    Its lights stay the ones chosen for its position.
  - Checked against thiefref at the library guard (obj 119): arms down,
    sword hanging in the right hand, as in the reference. The sword is
    part of the `mguard` mesh (its texture holds the blade).
  - On the PowerBook the frame time at the keeper is 52–53 ms
    (`bench 72`), as without motions.
- **Segment transforms** (`mm_transform_seg_any` 0x0062C840):
  - Rigid segments use the joint's position and orientation
    (`cCreature::MeshJointPosCallback` 0x00540940).
  - Stretchy segments (`MeshStretchyJointCallback` 0x005409E0) use the
    joint's position and the parent joint's orientation. Each vertex is
    first turned by `slerp(identity, joint's relative orientation,
    weight)`.
  - Joint parents: the humanoid table is at DromEd.exe 0x006E31A8
    (LTOE..HEAD: 2 3 4 5 6 7 8 8 8 18 18 18 10 11 12 13 14 15 8 9), the
    rope's at 0x006E7A08 (0 0 1 2 3 4 5 6 7).
  - Meshes on objects that are not creatures take the object's transform
    for every joint.
- **Drawing** (software pipeline): the triangles facing the camera are
  sorted by the sum of their vertices' depths, farthest first
  (`mm_polysort_global` 0x0062C090). Rigid triangles face the camera by
  their stored plane; stretchy ones by their transformed vertices
  (`mm_transform_stretchy_normals` 0x0062C620, on the screen in the
  original). Vertices are lit like the md light entries.
- **Reference rendering.** The reference's software renderer (16-bit,
  under Proton) draws mesh textures with their colour indices through
  `DARKPAL` instead of the GIF's own palette. The result is coloured
  speckles, a blue tabard with a yellow pattern on the guard and a blue
  sword. Remapping `txt16/Newguard.GIF`'s indices through `DARKPAL`
  gives exactly that picture (the software game mode is 8-bit, m3.7).
  In Direct3D mode the reference shows the
  GIF's colours (purple tabard, steel sword). The port kept them in
  m3.4; since m3.7 it follows the 8-bit software mode.
- **Idle motion choice.** The `Stand` schema holds three motions:
  `BH111o48`, `BH111210` and `BH111211`.
  - Every maneuver takes a random one (`cMotionSchema::GetRandomMotion`
    0x005364D0, `RandRange`; called by the `cSingleManeuver` and
    `cGroundActionManeuver` constructors), so an idle AI changes between
    them.
  - One reference shot caught the keeper with its arms raised, later
    ones with its arms down.
  - The port picks the same way, with a fixed-seed stand-in for
    `RandRange`.
- **Chaining motions** (2026-11-10). `BH111210` and `BH111211` are
  turns: the butt rotates about 112° to one side and moves 0.37 or 0.55
  units by the motion's end.
  - The original carries that into the next motion. Every motion starts
    from the multiped's current position and heading. The root turns to
    the end heading during the motion. A 500 ms cosine blend runs from
    the old motion's last frame (format in `re/formats/motion.md`).
  - The port first restarted every motion at the saved position and
    heading, so the keeper snapped back after each turn. It now plays
    them as `mp_update` does (`UnportedCreatures.cpp` `PoseFromMotion`).
    A trace of the cross-room keeper over 20 s shows no jump in heading,
    position or joints at the motion changes.
  - An idle creature therefore turns away and back at random and drifts
    a little with every turn, as in the original. The renderer finds its
    box and cells again each time a motion starts (`rendobj_update`).

## Player physics and walking (2026-11-10, m3.5)

- Physics frames (`PhysUpdate` 0x0050B6B0, `kMaxFrameLen` 80): whole
  80 ms frames while more than 80 ms have built up, else one frame of
  the rest. The sim itself counts each frame as 10 to 125 ms
  (`simtime.cpp` clamp; defaults at 0x006B16A0: 10, 125, scale 1.0).
  When frames are faster than 10 ms the sim runs ahead of real time.
  This is why the reference under Proton walks and turns further per
  key press than the PowerBook.
- Player model (`PhysCreateDefaultPlayer`): head (+1.8) and body (−0.6)
  spheres of radius 1.2; knee (−2.6), shin (−2.2) and foot (−3) points.
  Mass 180, elasticity 0, density 0.9. The head is on a spring (tension
  0.6, damping 0.02). The eye is 0.8 above the head: standing, the
  object is 3.0 above the floor and the eye 5.6.
- Walking (`cPlayerMode::UpdatePlayerSpeed` 0x0043A550):
  - forward 5.5 per unit of the "forward" command (creep 2.75); W is
    `+walkfast` = forward 2 = 11 per second;
  - back 2.75 (creep 1.375);
  - sideways 3.85 (creep 1.925), positive to the right.
  The velocity control pushes towards the wanted speed at
  min(11·mass·friction, 2000). Friction is 0.03·32 per contact facing
  up and 0 in the air.
- Collisions:
  - Spheres go through the spherecaster (polygons, edges, vertices),
    points through portal raycasts.
  - The model moves to 90 % of the way to the collision.
  - Foot, knee or shin against a face with |n.z| < 0.4 tries
    `CheckStep`: up 2, forward velocity·0.01, down 4. A floor there
    lifts the player by max(0.3, height) + 0.02 unless a sphere would
    hit something.
  - Otherwise the velocity loses its part into the surface (bounce
    0.1·elasticity) and the submodel gets a contact.
  - The rest of the frame is run again after each collision. More than
    32 collisions in a frame stop the model (`PhysEmergencyStop`).
  - The end position backs up 0.01 along the move ("the
    spherecaster's epsilon").
- Keyboard turning goes through the mouse look path
  (KEYBOARD_TURNING_SIMULATES_MOUSELOOK is compiled in: `UpdatePlayerSpeed`
  calls `headmoveSetKeyboardInput` 0x0041A5E0).
  `headmoveComputeKeyboardTurn` (0x0041A610) speeds the head up to
  48·256 1/65536 turns per 1024 ms and unit of "turn". Left/Right are
  `+turnleftfast`/`+turnrightfast`, ±2, so 131.8° per second. Rates at
  0x006A67E0: decelerate 768, accelerate 512, against the turn 1024
  (·256 per 1024 ms). DromEd 1.37 has no keyboard tilt
  (`headmoveComputeKeyboardTilt` is a later addition).
- Measured in thiefref:
  - At the start the eye is 28.50 6.50 5.60.
  - Four 0.5 s presses of W walk along heading 208, climb a step and
    end in the corner at 13.46 −5.82.
  - From `hall_east` (eye 8.12 on the landing) the walk west goes down
    the steps to x −34.80. There the cross room's rotating door
    (object 61, `P$RotDoor`, OBB physics) stops the player.
  - While walking the eye bobs by about 0.25 (the stride motions).
- thiefref: under Xvfb the `:` console stopped opening (2026-11-10).
  `where` and `goto` now use keys bound in the game copy's `user.bnd`
  (`j` = `player_cam_save where.cam`, `k` = `player_cam_load
  goto.cam`). `ctrl` must not be part of such a key: it is crouch.
  `goto` detaches the camera from the player; to move the player itself,
  start with `THIEFREF_AT=LOC`.

## Player motions, jump, crouch and lean (2026-11-10, m3.6)

- **Sim time** (`simtime.cpp`, `sSimTimingParams` 0x006B16A0): each
  frame's sim time is its real time clamped to 10..125 ms (scale 1.0).
  Under Proton the reference's frames are shorter than 10 ms, so its sim
  runs faster than real time; the host build reproduces that,
  `ppc_frame_ms=N` slows host frames to PowerBook-like times.
- **Player motions** (`phmotion.cpp`, table 0x006DC6C8): 17 entries of
  56 bytes: motion, duration, hold, number of offsets and up to three
  {submodel, vector} (0 head, 1 foot, 2 body). 1.37 has no
  `WeaponSwingCrouch` (Thief 2), so the leans are 11–16.
  `cPlayerMotion::Update` (0x00530330) moves each offset by
  (target − current)·t/duration until the duration has passed; a motion
  with a hold falls back to the rest motion after duration + hold.
  `Activate` ignores the active motion and honours Disable/Enable
  (1000/1001).
- **Mode motions** (`g_ModeMotions` 0x006ACDB8): {rest, stride left,
  stride right} per mode: stand 0/1/2, crouch 3/4/5, body carry 6/7/8,
  the other modes none. `SetMode` sets and activates the rest motion;
  landing in stand or jump mode plays `JumpLand` (9).
- **Head bob** (`cPlayerMovement::Update` 0x0043B130): a stride motion
  every 2.5 (below speed 5) to 4 (above 15) units of foot travel, on
  alternating feet, on the ground only while standing, crouching or
  carrying; the rest motion 100 ms after the last step once the player
  slows down. `LandOnGround`: landing motion when more than 200 ms passed
  since leaving the ground and falling faster than 2.
- **Head tilt** (`PhysAdjustPlayerHead` 0x00530650): the eye is the head
  submodel + 0.8; the neck (head − body + 30·up, rotated back by the
  heading) gives the bank and pitch while walking and leaning.
- **Binds** (`gen_bind.cpp`): the procs are static. They were found
  through the IB variable table: 140-byte entries holding the variable's
  name inline next to its proc pointer (leanleft 0x00418120, GetStates
  0x004181D0, leanright 0x00418220, leanforward 0x004182D0, jump
  0x00418380, crouch 0x00418420, crouchhold 0x00418480). Jump: with
  ground, water or climbing and not mantling, `PhysPlayerJump(14)`.
  Crouch toggles stand/crouch on the ground. Lean (on dry ground):
  stand 11/12/13, crouch 14/15/16; release returns to the rest motion.
- **`PhysPlayerJump`** (0x0052DE00): needs friction > 0.5; in water the
  speed is halved; the level velocity is scaled by **1.4** (0x3FB33333;
  the Thief 2 tree has 1.05), minus gravity direction × speed, × friction
  if ≤ 1; stand/crouch become jump mode, the foot contacts go.
- Against thiefref in the start room's corner (13.45 −5.81, heading
  208.1): crouched eye 3.60 (port 3.58 host, 3.59 PowerBook); leaning
  left 15.11 −7.02, pitch −1.6, bank −3.3 (port 15.13 −7.03 / 15.16
  −7.04, −1.6/−1.7, −3.4); jump eye peak 8.00 on the host, at least 7.84
  sampled in the reference.
- The training mission has 5 water cells (medium 2) and 1099 air cells.

## Object physics: the saved models and collisions (2026-11-10, analysis for Phase 5; port 2026-11-28, step 4.1)

What DromEd 1.37 does; the port's step 4.1 (phprop.cpp, phmods.cpp,
phmodobb.cpp, phref.cpp, phmodutl.cpp, collprop.cpp, collide.cpp,
phcore.cpp) follows it on the player's side. Format details:
`re/formats/physsys.md`.

- **`PHYS_SYSTEM`** (tag version 0.1; `PhysRead` 0x00529BC0, read on the
  physics type property's load notify): int physics version (29 in
  `miss1.mis`), then `cPhysModels::Read` (0x0051AE10): counts and
  models of the moving, stationary and inactive lists (each model: int
  type, then the model), a deferred-velocity count with 20-byte entries
  (version >= 23), then `cPhysContactLinks::Read` (>= 27) and the
  subscriptions (>= 17). In `miss1.mis` all 63 models are on the moving
  list and the rest of the block is 12 bytes.
- **Model** (`cPhysModel` 0x00514DA0, version 29): obj, number of
  submodels, flags (`kPMF_*`: 0x200 non-moveable, 0x800 player, 0x1000
  creature, 0x4000 rope, 0x8000 pressure plate, 0x100000 moving terrain,
  0x200000 door, 0x400000 AI collides; door and moving terrain are set
  again from `P$RotDoor`/`P$TransDoor`/`P$MovingTer` on load), gravity,
  type per submodel, base friction, medium, spring tension and damping
  per submodel, point vs terrain, pass-through time, attachments count
  and attached flag, rotation and rest axes, climbing object, rope
  segment and percentage, mantling state and target vector, one int
  (version >= 25), a 72-byte position record per submodel and one for
  the model (`Position` 22 bytes three times: location, end, target;
  padding, pointer), centre of gravity, offset per submodel, for a
  pressure plate its state (and limit vector while moving), then
  dynamics (flag 1: one 116-byte `cPhysDynData`; 2: one plus a counted
  list) and controls (the same with 76-byte `cPhysCtrlData`). In
  `cPhysDynData` the velocity is at +0x1C and the mass at +0x5C,
  elasticity +0x60, density +0x64; `cPhysCtrlData`'s type at +8
  (`kPCT_` 1 velocity, 2 rotational velocity, 4 location, 8 rotation).
- **Subclasses**: sphere and point models (types 0 sphere, 2 point,
  4 sphere hat) add a radius per submodel; OBB models (type 3, six
  submodels, one per face) add an offset vector (>= 24), the edge
  lengths, the edge-trigger flag (>= 16) and the climbable sides bitmask
  (>= 20). `miss1.mis`: 54 OBBs (doors, crates, furniture), four
  creatures as two spheres (radii 1.0/1.2, flags 0x401000), three
  single spheres, two ropes as eight points (flags 0x405000).
- **The cross room's door** (object 61): OBB at x −36.13, edges 3.5 ×
  0.25 × 4 turned by 90°, so its face is at −36.0. With the body
  sphere's radius 1.2, that is the reference's stop at −34.80.
- **Collision dispatch** (`CheckSubModelCollisions` 0x00507BF0): table
  at 0x006D6278 by submodel type × other model's type; sphere or point
  vs OBB is 0x00507530, sphere vs sphere 0x00506950. Sphere submodels
  already in contact with the other model's submodel are not checked
  again; an OBB is checked once (submodel 0) and, for a non-player,
  skipped while in contact. The player against an OBB relies on the
  face test itself: in contact, the constraint keeps him on the face
  plane, both distances stay positive, no collision.
- **Sphere vs OBB** (0x00507530): no collision for a player's point
  model against an OBB with climbable sides, or a sphere hat's submodel
  1. Radius + 0.001. Face normals are the rows of the facing's matrix
  and their negatives (`GetNormals` 0x0051AA50); each face's constant is
  n·(location + M·offset + n·edge/2) (`GetConstants` 0x0051ABD0); the
  sphere's start and end distances to each face plane (+radius) give
  the latest entry; outside any face at both ends means no collision.
  The collision is `kPC_OBBObject` (4) at dt·entry; an edge trigger
  also reports exits (side −(i+1), inside epsilon 0.01).
- **Result** (`DetermineCollisionResult` 0x0050AD10): `CollideTest`
  combines both objects' `P$Collision` (inherited) bits;
  `COLLISION_NORESULT` (0x10) lets them pass, edge triggers only send
  enter/exit messages, otherwise they bounce. In `miss1.mis` nearly
  every physics object has 1 (bounce).
- **Contacts** (`ConstrainFromObjects` 0x00505BC0): a contact breaks
  beyond the break distance (×3 for doors) or off the face. For the
  player only some contacts become constraints: doors (whole model),
  OBBs controlled in location and rotation, and moving terrain or
  pressure plates that are moving. In `miss1.mis` every OBB (doors,
  crates, furniture, bookcases) has controls of type 0xC (location and
  rotation), so all of them constrain the player's submodel; the
  creatures are location-controlled (type 4) and constrain it too; only
  the three loose spheres (objects 162, 182, 349, no controls) are
  plain contacts that 1.37 pushes (`UpdateObjectContacts`).
- **Bounce** (`BounceSphereOBB` 0x0050A570): the sphere's velocity into
  the face goes, plus 2 % of a one-dimensional elastic exchange (the
  OBB counts 200 when location-controlled and still: the player, 180,
  goes back by about 0.1 % of his speed); doors and location-controlled
  OBBs keep zero velocity. `BounceSpheres` (0x0050A010): half of the
  exchange, a location-controlled sphere counts 1000 and stands still.
  The player's elasticity is 0, so every touch makes a contact (break
  velocity 5); a contact on the foot lands the player, any contact puts
  him back in the stand mode (`CheckSphereOBBContact`).
- **Port, step 4.1** (host, 2026-11-28): PHYS_SYSTEM read through the
  PhysType property's load notification (63 models), the models filed
  by cell after the load (phref.cpp: `PortalCellsInArea` over each
  model's box, at most 64 cells), each frame the player's box (move
  plus 2.5) finds the near models; sphere vs OBB and sphere vs sphere,
  object contacts, constraints, bounce. Measured on the host: the hall
  walk stops at the door at x −34.79/−34.80 (reference −34.80);
  bookcase 10 from the front y 150.57 (face 149.37 + 1.2) and from the
  side x −21.56 (face −22.775 + 1.2, less the 0.01 of `UpdatePositions`).
  Left out: the objects' own movement (velocities, pushing, doors
  opening), stepping onto OBBs (`CheckStep` with `RayOBBCollideCheck`
  0x0050AAC0), climbing, sphere hats, the collision events and script
  messages, `PhysWrite`, the contact links block.

## Software game mode: 8 bits through DARKPAL (2026-11-10, m3.7)

- **The game mode is 8-bit.** With the software renderer, 1.37 sets a
  640x480 8-bit mode even with `game_screen_depth 16`: the current mode
  (index 0x14 at 0x00794B10, table 0x00794D00) has 8 bits per pixel.
  `palmgr_update_pal_slot` (0x0042F9D0) then sends only slot 0's palette
  to the screen (`gr_set_pal`); the other slots get no 16-bit tables.
  Every texel, of the terrain, the sky and the objects, is shown as a
  slot 0 index. Slot 0 holds `DARKPAL`, the `RENDPARAMS` palette.
- **Wine shifts the reference's colours.** Proton turns the 8-bit
  screen into the X display with its own conversion. This is why
  thiefref's screenshots had channel values no 16-bit screen gives
  (m3.2). The game's own `screen_dump` (bound to `l` by
  `tools/thiefref.sh`) writes the 8-bit canvas with its palette as
  `dumpNNN.pcx` in the game folder. That file is the true picture.
  Gamma is 1.0: the gamma table and the hardware ramp are identity.
- **One table of indices** (`g_tluc`, 256 x 256 at 0x007BC3B0): row x,
  column y is colour y seen through x.
  - `init_color_tables` (0x0043F6C0, through `RendererPalChange`)
    builds it with `build_tluc_table` (0x0043F740).
  - It points `grd_light_table` (0x00FFB2D8) at row 128 and
    `g2pt_tluc_table` at row 0, the 64 medium cluts (0x00F8EE20) at
    rows 192.., and clears the haze, exit and entry cluts.
  - Rows: identity rows; 4 water banks of 16 rows from row 192 (row
    `(12 + bank) * 16 + k` mixes towards the bank's colour by
    `k * 0x2000 / 3 + 0x5555`, 1/3 to 23/24); light rows 128..143
    (`128 + k` mixes towards black by `(16 - k) / 16`); bright rows
    144..151 (`144 + k` towards white by `k / 16`).
  - Water banks: `cWaterBanks::Reset` (0x00418910) gives every bank
    `gDefaults`, RGB 40, 50, 10 (alpha 0.35).
- **`compute_color_mix`** (0x0043F550): mixes palette colour a with an
  RGB value in 16.16 and takes the result through slot 0's inverse
  palette (5 bits per channel, `r | g << 5 | b << 10`).
  `shade_using_ipal` (0x006AE090) is 1; the other path searches the
  palette (`ShadClosestCol`).
- **The inverse palette** (`palmgr_get_ipal` → `calc_ipal` 0x0042F970 →
  `gr_calc_ipal` 0x005DC0A0): Spencer Thomas's incremental inverse
  colour map.
  - `inv_cmap` is at 0x005DC170, with its red, green and blue loops at
    0x005DC370, 0x005DC520 and 0x005DC850. It measures squared
    distances to the cell centres (component × 8 + 4), and the first
    colour wins ties.
  - Its min/max tracking starts with prevmax 0 and prevmin colormax. A
    few cells therefore keep a colour that is not the nearest: 15 of
    32768 for `DARKPAL` against a full search.
  - `retro68/Tech/dev2d/ipal.c` follows the walk. It gives the
    reference's table byte for byte, read from the running game with
    winedbg. `Dark/render.cpp` gives all 65536 entries of `g_tluc`.
- **Surface builders** (`pt_surfbuild_8` 0x00548473 and its other sizes,
  row helper 0x005481C0) interpolate the lightmap in 1/16 rows (`lm *
  16`, 8 fraction bits) and look up `grd_light_table[(light >> 8) << 8 |
  texel]`. Lightmap byte `lm` uses row `lm >> 4`, as the port already
  did.
- **Port.** The port keeps its 16-bit screen. `portsurf.cpp` turns the
  light rows into 16-bit colours of `DARKPAL`, each component rounded to
  the nearest level, which gives the 8-bit game's pixels. Against the
  game's dumps quantised to RGB555, the PowerBook's pictures agree
  within one level on 84–99 % of the pixels in six of the seven m3.2
  views (31 % under the sky's fine clouds). What is left against the
  raw dumps (0.4–3 levels darker) is the RGB555 limit itself: dark
  `DARKPAL` entries such as (4, 4, 4) have no 16-bit value.
- **Objects.** 8-bit mode shows the objects' and creatures' texels as
  `DARKPAL` indices as well. That explains m3.4's speckled guard in the
  software reference. The port does the same (objmodel.cpp): no remap,
  which also saves a pass over every such texture at load time; the
  frame costs the same either way.

## Water in the software renderer (2026-11-10, m3.8)

- **The surface texture.** The software modes take the `waterhw`
  family's textures from `fam\water\` instead (`fam_name_examine_dir`
  0x004100E0, `family_reload_water` 0x004108C0; the pair of names at
  0x006A1C80, index = hardware mode). The training mission's TXLIST
  names `waterhw\blin` and `blout` (ids 73, 74). In `water\` both are
  65 % index 0, with grey streaks (indices 7, 8, 168–170).
- **Transparency.** `cImageResource::LoadData` (0x00642C70) sets
  `BMF_TRANS` (flags bit 0) on every 8-bit image with an index 0
  anywhere. In the training mission only the two water textures have
  one. `create_mipmapped_texture` (0x00420260) gives a `BMF_TRANS`
  texture its full size only. The water surface polygons have flag 4
  (not lit), so they are drawn from the raw texture with the
  transparent mapper (`ptmap_transp` 0x005E0070, chosen by
  0x005DFDF0). That mapper leaves index 0 out and chains no clut.
- **Cluts.** `init_color_tables` (0x0043F6C0) points clut ids 192..255
  (`pt_clut_list` 0x00F8EB20) at the rows of the same number. It clears
  the medium entry, exit and haze cluts (256 bytes each) and sets
  `pt_medium_haze_clut[2]` (water) to `GetWaterBankClut(0)`, 192.
  - `add_region` (0x0054ACB0) gives a newly reached cell its source's
    `ClutChain`. Through a portal with a `clut_id` (the water surface),
    it adds the source medium's exit clut, else its motion or medium
    haze plus `compute_water_clut`, and the new medium's entry clut,
    which is applied first. A second way into a cell changes nothing.
  - `draw_region` (0x0054D360) draws a hazing cell through its haze
    clut plus `compute_water_clut` after the chain, other cells through
    the chain alone, and medium 255 through `pt_clut_list[255]`.
  - `compute_water_clut` (0x0054D260) ignores its distances and returns
    `water_clut[8]` = 4 (table at 0x006EC240). Water is therefore seen
    through row 196, half-way to the bank's colour.
  - `pt_get_clut` (0x00549650) composes a chain into one of 4 cached
    tables: clut, then clut2, then each earlier link.
- **Per flow group.** `cFlowColorProp::RebuildConcrete` sets
  `pt_motion_haze_clut[flow]` to the bank's rows. The training
  mission's flow groups have `FlowColor` banks 0–2, and its
  `WATERBANKS` chunk gives all four banks RGB 40, 50, 10 (alpha 0.35),
  the default. So every bank's rows are equal there.
- **Port.**
  - `Dark/pt_clut.cpp`; the chain is in `portal.cpp`'s cell state;
    `draw_region` picks the cell's clut.
  - `portsurf.cpp` turns a clut into 16-bit tables once (palette and
    light rows through it, 4 kept by content).
  - A surface is built through its cell's tables and rebuilt only when
    it is seen through another clut, so the haze costs nothing per
    pixel.
  - `texmem.cpp` loads `waterhw` from `water`, sets `BMF_TRANS` and
    keeps one level for such textures.
- **Against the game's dumps** (pool from above and from inside): the
  same picture except where the streaks lie. 1.37 moves the water
  texture (cell motion), which the port does since m3.9 ("Flowing
  water: cell motion").

## Flowing water: cell motion (2026-11-11, m3.9)

- **Data**: the `CELL_MOTION` chunk (version 0.1, 8960 bytes) follows
  the `WR` chunk; the world rep's load listener reads it (0x0045D930,
  0x0045D9B0; open and version check 0x0045DA40). Before that, 0x0045D9E0
  clears both tables and sets every entry to `in_motion` 1, major
  axis Z.
  - 256 × 21 bytes of `portal_cell_motion` (0x00F70B80): centre (3
    floats), angle (`mxs_ang`, u16), `in_motion` (u32 at +0xE), major
    axis (u8 at +0x12: 0 x, 1 y, 2 z), 2 pad bytes.
  - 256 × 14 bytes of `g_aMedMoCellMotion` (0x00FE89C0): centre change
    per second (3 floats), angle change per second (s16).
  - `FLOW_TEX` is the editor's (`g_aEdMedMoSurface`), not needed.
  - Training mission: motion 1 (the pool) slides 1 unit per second
    along +y. Motion 2 (a patch south of the pool) turns by 910 per
    second (5° per second) about (−22.5, 165.5, −1.5).
- **Update**: `MedMoUpdateCellMotion` (0x0041FAC0), called from
  `update_terrain_animation` with the sim frame time before the
  animated lights:
  - entries 1..255 with `in_motion`: centre += change × ms × 0.001;
  - angle = (short) ftol(angle + angle change × seconds);
  - when the new angle is 0 and the angle change 0, each coordinate
    outside ±63 becomes (int & 63) + its fraction. The texture repeats
    every 8 units, so nothing moves.
- **Mapping**: `draw_surface` takes the motion path when the polygon's
  `motion_index` is set and that entry is `in_motion`. Then
  `portal_position_portal_texture` (0x00554AA0) replaces the polygon's
  own texture axes:
  - anchor = the centre projected into the plane along the major axis
    (0x00554D90 x, 0x00554DD0 y, 0x00554E10 z; a zero normal component
    leaves it alone);
  - u and v are 4.0 units long (0x0068D100), turned by the angle. For
    axis Z: u = (cos, sin), v = (sin, −cos), times 4, projected the
    same way;
  - `texture_mag` = the longer of the two;
  - the vectors are turned into camera space and scaled like the
    polygon's own axes: 2^(6 − mip − wlog) of the texture, i.e. 64
    texels per u (the port's `64 >> mip`).
- **Sim time**: the sim clock clamps each frame to 10..125 ms. Under
  Proton 1.37 draws faster than 100 fps, so its sim (and the flow) runs
  about 2.4 times faster than the wall clock. The host build does the
  same without `ppc_frame_ms`. The PowerBook (34–47 ms per frame) runs
  in real time.
- **Against the reference**: each screen grab of 1.37 matches a port
  frame of known sim time with correlation 0.91–0.96 (same texture,
  scale and direction). Grabs 1.1, 2.7 and 4.8 s apart advance by 2.33,
  2.42 and 2.44 units per second, the clamp's rate. On the PowerBook,
  shots match the host's frames at 0.97–0.99. The pool advances 1.2 s
  of sim time per shot (1.36 s wall, the shot frames clamped to
  125 ms), and the turning patch 2.1 s over 2.3 s.

## Animated lights (2026-11-10)

- **Property.** `P$AnimLight` (litprop.cpp `sAnimLightProp`, 68 bytes):
  - `sLightPropCore`: brightness and an offset, 16 bytes.
  - `sAnimLight`, 44 bytes: refresh, first_light_to_cell u16,
    num_cells_reached u16, light_data_index s16, mode s16, rising and
    falling times in ms, min, max and current brightness, is_rising,
    countdown_ms, inactive.
  - Then the radius and the notify-script flag.
  - The lighting compile writes one per lit object into the mission.
    `miss1.mis` has 9, all mode 4 (stuck on maximum, brightness = max),
    so the training's animated lights never change.
- **Timer** (`AnimLightUpdateTimer` 0x004015A0): rising/falling times
  under 5 ms become 63. Each time the countdown passes 0 it flips
  is_rising and starts a period of the new direction.
  - Smooth brighten and dim stop at their end.
  - Flicker periods are 0.5..1.5 times the time (`Rand`).
  - Flip and flicker show min while rising and max while falling.
  - Smooth modes interpolate over the period.
  - Random takes min + Rand × (max − min) / 32767 per period.
  - Coherent steps by 0.6 × (max − min) × (Rand − 0x4000) / 32767,
    halved and reversed when it would leave the range.
- **Intensity** (`AnimLightFlagCells` 0x004013B0):
  `portal_anim_light_intensity[light] = ftol(255.0 / max × brightness)`.
  It also sets bit `pos_in_cell_palette` of
  `changed_anim_light_bitmask` (+0x34) in every cell of the light's
  pairs. The pairs are 4 bytes: cell u16, position u8, filler u8.
  `set_object_light` passes the brightness on to the object lighting.
  `ObjAnimLightFrameUpdate` (0x0041E640) takes the frame's ms: it
  advances every light and flags the changed ones. A light that turns
  around with notify_script set sends "LightChange" to its object.
- **Surfaces.** `draw_region` (0x0054D360) uncaches every polygon whose
  `anim_light_bitmask` meets the cell's changed mask, whether it faces
  the camera or not, then clears the mask.
  - `compute_lightmap` copies the static map, then adds each animated
    map × intensity >> 8, clamped to 255 (`add_to_temp_lightmap`
    0x00547390).
  - Bit k of a lightmap's mask is light `anim_light_index_list[k]` of
    its cell; the maps follow in the order of the set bits.
  - At maximum the intensity is 255, so an animated map adds one level
    less than its raw value. Before this the port added the raw value:
    one level too bright. On the PowerBook the start room's views moved
    closer to the game's dumps (4.04 → 3.93, hall east 2.83 → 2.72).
- **`rand.cpp`.** `Rand` is `Rand250() & 0x7FFF`.
  - R250: 250 words; the new word is the XOR of index1 and index1 + 103.
  - The seed fills the table, then sets 32 diagonal words (3 + 7k: bit
    31 − k, the bits above cleared) and draws 1000 numbers.
  - `RandInit` seeds from `timeGetTime`, so every run differs. The port
    fills the table with the LCG step alone, and test runs
    (`ppc_mission`, or `ppc_rand_seed N`) use a fixed seed.

## Retail CDs: Thief Gold English (2026-11-10)

- Two CDs (Eidos 1999, English; the installer also offers German as
  setup language only). InstallShield 5 (`setup.exe`, `SETUP.INS`); the
  game is **not packed**: CD1 `THIEF/` (exe, `*.crf`, `dark.gam`,
  `DEATH/SUCCESS.AVI`) and CD2 `THIEF/` (all `*.mis`, mission OSMs,
  `fam.crf`, the briefing and cut-scene AVIs) are plain files.
  `data1.cab` is a 469-byte placeholder; `_sys1/_user1.cab` hold only
  the installer.
- `SETUP.INS` refuses any NT-family Windows ("Windows NT Install
  detected"), which is why it fails under Wine/Bottles' default Windows
  version. It only copies files and writes `install.cfg`
  (`cd_path`, `install_path`, `language english`, `resname_base`,
  `load_path`, `script_module_path`, `movie_path`).
- Installed by copying both `THIEF/` trees into
  `$THIEF_CD_INSTALL_DIR` (`game_files/thiefgold-cd-en/`, ignored) plus
  an `install.cfg` with `.\` paths. `THIEF.EXE` (2,240,000 bytes,
  ProductVersion 1.37) boots there to the main menu under GE-Proton
  11-11 (software renderer, private Xvfb); no CD check.
- Resources carry only `english/` subdirectories (e.g. `strings.crf`,
  `intrface.crf`): this is the English data Phase 8 needs.

## Database load (2026-11-11, critical path step 1)

- **Messages.** `dbfile` loads through database messages that
  `DispatchMsg` 0x0040C2A0 hands to the loop dispatcher (`ILoop`; before
  a mode runs, a private dispatcher, `DispatchInit` 0x0040C1B0).
  - The loop message is 0x80000.
  - The data is { ulong msg; ITagFile *file }. The low byte of `msg` is
    the kind: 0 reset, 1 load, 2 save, 4 after the load. The bits above
    are the partitions being loaded.
- **`dbLoadTagFile` 0x0040B170**:
  1. Sends a reset.
  2. Calls `dbMergeLoadTagFile`.
  3. For partitions that no file supplied (the complement within
     0x71F00), sends kind 4 with those bits.
  4. Sends kind 4 with no partition.
  5. Calls `ISimManager` (vtable +0x1C).
- **`dbMergeLoadTagFile` 0x0040B210**:
  - Takes the file's partitions from its `FILE_TYPE` block (u32). Without
    one, it falls back to the mission header (0x31900) or to everything
    (0x71F00).
  - Then it walks a two-entry table of partition masks at 0x006A04F0,
    with names at 0x006A04F8 ("gamesys", …). An entry whose bits the file
    lacks is loaded from the file named in a 256-byte name block
    (`GAM_FILE` for the game system).
  - Each loaded part gets kind 1 with its file, then kind 4.
- **Partitions in the data.** `miss1.mis` `FILE_TYPE` = 0x31900,
  `dark.gam` = 0x40200. `load_file` 0x0040BAA0 uses 0x71F00,
  `load_gamesys` 0x0040BEA0 uses 0x40200.
- **`cObjectSystem::DatabaseNotify` 0x0042D050** switches on
  `msg & 0x800000FF`.
  - Reset: clears the object lists, the remap table and the active bit
    array.
  - Load:
    - with bit 0x100, the remap table;
    - `LoadActiveArray` 0x0042CCA0 (block `ObjVec`);
    - with 0x200, object −1 set active, then the lowest archetype;
    - `build_obj_lists`.
  - Every message then goes to the link manager (+0x18, vtable +0x14),
    the property manager (+0x14, +0x14) and the trait manager (+0x1C,
    +0x60); the trait manager comes first only for kind 3, so the root
    archetype exists for the others (confirmed in `Init` 0x0042BFC0, 1.3).
  - Kind 4 ends with `send_post_load`.
- **`ObjVec` 0.2** in both files:
  - s32 minimum ID −6144, s32 maximum 2048;
  - then a bit array of (max − min) bits (1024 bytes), one bit per
    object ID that exists. Archetypes are negative, concrete objects
    positive.
  - When an ID is already taken during a merge load, the object gets a
    free ID and an entry in the remap table (`AddObjMappingToTable`).

- **Application aggregate** (`genagg.cpp`, 2026-11-11):
  - `cGenericAggregate::Init` 0x005DA330 sorts the members' controls by
    priority, lowest first, with the CRT's `qsort` (not stable; the port
    uses a copy of it). Then it applies the "before/after" constraints
    (`cPriGuidSetBase::ApplyConstraints` 0x005DAB30, which swaps only
    entries of equal priority, at most 1000 passes).
  - Init calls Connect on every control, then PostConnect on every one,
    then Init on every one.
  - `End` 0x005DA570 calls End from the last control back to the first,
    then Disconnect in the same order.
  - A `QueryInterface` through the aggregate AddRefs the aggregate, not
    the member.

- **Loop dispatcher** (darkloop, `dispatch.cpp`; 2026-11-11):
  - A dispatcher (`cLoopDispatch`, one per running mode) holds the mode's
    clients plus the base mode's, one list per message bit. Each list is
    sorted by priority, lowest first, with the CRT `qsort`, then by the
    clients' constraints (`sLoopClientDesc` +0x4C, kind 1 = before).
    The dispatcher always takes `kMsgStart`/`kMsgEnd`; it sends
    `kMsgStart` when made and `kMsgEnd` (reverse) when destroyed.
  - A client ID without a client may name a mode; its clients are added
    in its place (`AddClientsFromMode` 0x0061A810). IDs already present
    are skipped.
  - `SendMessage` 0x0061B700: forward or reverse by `flags & 1`; a client
    answering 1 stops it with `E_FAIL`; `S_FALSE` when the dispatcher
    does not take the message.
  - Posted messages: 16 entries (`cLoopQueue`); `ProcessQueue` stops at
    the first send that is not `S_OK` (an uninterested `S_FALSE`
    included) and leaves the rest queued. `PostSimpleMessage` passes
    flags 0, so the message goes in reverse order.
  - `cLoop::Go` 0x00619570 per frame: `kMsgBeginFrame`, the normal or
    pause frame (game shell `PumpEvents` around it), the queue,
    `kMsgEndFrame` (reverse). Mode changes take effect after the frame:
    the old mode gets `kMsgExitMode` or `kMsgSuspendMode` (reverse), the
    new one `kMsgEnterMode` or `kMsgResumeMode` at the start of the next
    frame, then `kMsgMinorModeChange`. `ChangeMode` makes the new
    dispatcher at once (its clients get `kMsgStart` during the call).
    `kLoopModeUnwindTo` ends the stacked modes above the target at once
    and resumes the target with its own minor mode.
  - 1.37 quirks kept: every mode change sets the unpause request, and
    the pause handling sets the paused bit for unpausing too
    (0x006197C8), so `IsPaused` stays TRUE and `Pause(TRUE)` has no
    effect after the first mode change. `ChangeMode` never releases the
    mode it looked up (a reference leak). `Terminate` leaves the stacked
    modes alone. `cLoop::gm_pLoop` is not cleared on destruction (the
    port clears it).
  - `DispatchMsg` 0x0040C2A0 sends forward to the current dispatcher;
    without a mode, to a dispatcher of the base mode for the messages
    0xFFFF0C00 (Load/Save and the application's), rebuilt when the base
    mode changes. `DispatchMsgAllClients` makes a dispatcher of
    `LOOPID_AllClients` for the one message.

- **Object system core** (`objsys`, `objquery`, `objremap`; 2026-11-11):
  - `cObjectSystem` joins the aggregate as `IID_IObjectSystem`, control
    priority 0x4000, after the property manager (and after the interface
    at 0x0066EFF8, which `netman.obj` and `simtime.obj` use: most likely
    `INetManager`). `Init` 0x0042BFC0 reads `obj_min`/`obj_max`
    (defaults −128/128; `dark.cfg` sets −6144/2048), rounds them out to
    multiples of 8, allocates the bit array without clearing it (the
    engine's first reset does), gets the three managers and makes the
    `Transient` (no inherit) and `Immobile` bool properties (sparse
    hash). `SymName` is fetched on first use. The mission sub-partition
    filter (0x1000) claims every object, abstract ones included.
  - IDs: abstract ones from −1 down (first free bit), concrete ones from
    the free list, else `++TopObj`. Destroying the top concrete ID
    lowers `TopObj` instead of freeing it. `BeginCreate` 0x0042C570
    clones an existing concrete non-donor: archetype from the trait
    manager, then `CloneObject` (donors except priority 0, then the
    properties without flag 0x40 that the source has itself). 1.37 goes
    on with ID 0 when the IDs run out.
  - Notification order (`notify_obj` 0x0042D920): property, link, trait
    manager, then the listeners; for a deletion the listeners first.
  - `Destroy` while locked queues the ID once (S_FALSE); the last
    `Unlock` destroys the queue and returns S_OK, the others S_FALSE.
  - Save hides transient objects (unless `save_transients`) and writes
    `ObjVec` (IDs little-endian). `LoadActiveArray` returns E_FAIL
    without closing the block when the file's ID space does not fit.
  - `OBJ_MAP` 0.2: { s32 id, u32 size, name }; older versions 16-byte
    names. A name not in the gamesys becomes an archetype under
    "Missing". Only IDs that differ are mapped.
  - The proxy/host slots (0x80–0x98) are the shared tree's network code;
    `ObjNetworkCategory` is 0 for Thief's objects, so they take the local
    paths. `GetCoreProperty(kSymNameProperty)` answers
    `GetProperty(-1)` the first time (it makes the property but returns
    the old NULL).
  - Host test `tests/host/objsys_test.cpp` (ASan/UBSan clean); with
    `THIEF_ROOT` it loads the `ObjVec` of `dark.gam` (5518 abstract
    objects) and `miss1.mis` (233 concrete).

- **Property system** (`dataops`, `propstor`, `property`, `propman`,
  `propface`, `propmix`, `propnull`, `propsave`, `strprop`, `nameprop`;
  2026-11-11):
  - A property object is the typed interface (+0), a reference count
    (+4), `cStoredProperty` (+8: description +0x0C, ID +0x3C, store
    +0x50, donor trait +0x54, exemplar trait +0x58, flags +0x5C), a
    `cDelegatingPropertyStore` over the store (+0xAC, handed out by
    `QueryInterface(IID_IPropertyStore)` where a class answers it) and the
    editor-created flag (+0xB8). The constructor registers with the
    property manager (`AddProperty`, ID = array index) and gives the store
    the ID; the `Create*Property` functions then `SetOps` the store with
    a static ops object (bool 0x007E0CB0, int 0x007E0CB8, label
    0x007E0CA0, string 0x007E0CE8).
  - The typed slots pass the caller's 4-byte `TYPE` storage to the store
    as the `sDatum` itself. The bit-vector store (`kPropertyImplBoolean`)
    writes the value in `Get` but returns FALSE, and `Delete` returns
    S_FALSE without deleting (and `cStoredProperty::Delete`, which asks
    `Get` first, never reaches it). Kept.
  - Type descriptions: int "int"/4, bool "BOOL"/4, float "float"/4,
    label "Label"/16, vector "Vector"/12, others "Unknown"/0; the null
    property is "NULL", type "None", ID −1, `Create`/`Copy`/`Delete`
    E_FAIL.
  - Property manager (`IID_IPropertyManager`, priority 0x4000, after the
    property editor's interface 0x0068DA40, not in the port): null
    property at index 0 and in deleted slots; a caseless name set of 101
    buckets; a duplicate name is a `CriticalMsg` ("Duplicate Property
    %s") and leaves the property with ID −1 (its destructor would then
    unregister the first one by name). `Notify`/`BeginIter` walk a
    depth-first order: properties in ID order, each after the ones its
    `kPropertyRequires` constraints name. `Init` creates the shared
    sparse-hash table (`cObjPropDatumHashTable`, size 10); `End` deletes
    every property whatever holds it.
  - `P$` blocks: tag "P$" + the first 9 characters of the name, version
    2.(property version << 16 | ops version): simple ops 4, labels 16,
    vectors 12, strings 0x11 (u32 length with terminator, text; older
    blocks the text alone in `version` bytes). Each value: s32 object, u32
    size, data; the reader seeks to the end of each value whatever the
    store read, and skips objects outside the load partition or not
    existing after remapping.
  - Strings are `cAnsiStr` values (the slots give the text). `nameprop`
    (`SymName`, flags 0xC1) keeps a caseless table text → object that
    points to the stored texts; a name another object has becomes
    "Object#<id>"; Reset and PostLoad rebuild it. `QueryInterface`
    answers `IStringProperty`, `IInvStringProperty` and `IPropertyStore`.
  - Left out: the editor (`CreateEditor`, struct descriptions in
    `PropertyInterfacesInit`), time statistics, crash-report blame names,
    `tm_init_win32` in the manager's `Init`.
  - Host test `tests/host/property_test.cpp` (real object system and
    property manager, fake link/trait managers; ASan clean apart from the
    deliberately leaked duplicate): with `THIEF_ROOT` the `SymName`,
    `HitPoints`, `ModelName` and `Scale` blocks of `dark.gam` and
    `miss1.mis` load 5631/64/945/74 values, as many as the blocks hold,
    and every name finds its object.
- **Link system** (`relation`, `relinver`, `relnull`, `linkman`,
  `linkstor`, `linkdata`, `linkdb`, `linkset`, `lnkbyobj`, `linkboth`,
  `linkarry`, `lnkquery`, `linkqdb`, `querynul`, `link`; 2026-11-11;
  format details in `re/formats/links.md`):
  - A `LinkID` is flavor (signed 12 bits, bits 20..31) | partition
    (bits 16..19) | index (16 bits). Partition 0 holds links whose ends
    are both abstract, 1 the rest; a negative flavor is the inverse
    relation, which sees each link from its destination
    (`LINKID_INVERT`).
  - Link manager (`IID_ILinkManager` + `IID_ILinkManagerInternal`,
    priority 0x4000): relations by ID (null relation "NULL"/"None" at 0
    and in removed slots) and in a caseless name set of 101 buckets;
    `GetRelationNamed` strips leading "~" and returns the inverse.
    `cLinkManagerKnower::linkMan` 0x007DCC4C is set by `Init`, which
    also makes the shared databases (`LinkDatabases::DBs` 0x007DCC48:
    links by source, by destination, by object pair, and the managed
    link data table, 101 buckets keyed with `HashPtr`). `End` removes
    every relation whatever holds it.
  - Standard relations keep their links in a `LinkArray` (three
    partitions of (source, dest) pairs, free entries chained through
    `dest`), their data in the shared table, and one query database
    per case (none/source/dest/both known). `CreateRelationFromLinkStore`
    gives a relation that answers the source or destination case its
    own by-source database. The store and the array's query database come
    from one delegate object (`cLinkArrayDelegate`), created lazily by
    its `QueryInterface`. The array store's `RemoveRelation` cannot
    clear the relation (`SetRelation` refuses a second one): kept.
  - `AddFull` sends Birth, plus Modify when data is given. `Remove`
    under a lock (`ILinkManager::Lock`, a serial) only records the
    death: the link stays until the last `Unlock`, and queries made
    after the death skip it (`LinkValid`). Links born after a query's
    lock are skipped too. Every query takes a lock of its own.
  - `ILinkManager::Query` with flavor 0 runs the query databases of the
    case and, turned around (`Inverse`), those of the opposite case:
    with only the destination known it also returns the links from
    that object, inverted.
  - `cLinksByObjQuery` (no source given) skips the first full table
    slot and stops when the first object's matches run out (1.37 as
    it is; only queries over every relation reach it).
  - Port fix: `AddQueryDB` starts a new entry at count 0 and
    `RemoveQueryDB` drops it when the count reaches 0. A database added
    once therefore stays after its removal, and the private database of
    a removed relation is used after it is freed. The port counts from
    1.
  - `L$`/`LD$` loads drop links whose ends do not exist after remapping
    or lie outside the load partition. `dark.gam` has one `MetaProp`
    link from object 1 that is dropped this way. The mission's
    `OBJ_MAP` finds the game system's names only after its post-load
    (`dbMergeLoadTagFile` sends kind 4 after each file).
  - Host test `tests/host/link_test.cpp` (real object system, property
    and link managers, fake trait manager; ASan clean) covers IDs,
    names, inverses, every query case, listeners, locks, object
    deletion, save and load. With `THIEF_ROOT` all 58 relations of
    `dark.gam`/`miss1.mis` load 6561 links, every record that can
    load, and 6431/6431 data records match the bytes on disk.
  - Left out for now: `linkprop` (property-backed relations),
    `proplink` (linked properties) and `osetlnkq`; they come with
    their first users.
- **Trait system** (`traitman`, `traitq`, `trait`, `traisrch`, `donorq`,
  `trcache`, `traitlnk`, `traitprp`, `traitnul`; 2026-11-11):
  - The hierarchy is the `MetaProp` relation (flags NoEdit, data
    `tMetaPropertyPriority`, 4 bytes, AutoCreate), made by
    `InitTraitRelations` 0x004FA290 with a private source database over
    `PrioritizedLinksByObj` 0x007E0D0C (each object's links in falling
    priority) and a private destination database. The archetype link
    has priority 0, metaproperties positive (searched before the
    archetype) or negative. 1.37 has no `TermTraitRelations`; the link
    manager's `End` removes the relation.
  - `DonorType` (int, array store over the whole object range, flags
    0xC1) marks donors: 0 archetype, 1 metaproperty; `ObjIsDonor` is
    `IsRelevant`. `SymName` (flags 0xC1, hash store) names them.
    Default and every post-load set up the root archetype −1 "Object"
    and the "MetaProperty" archetype (`CreateBaseArchetype`, so a loaded
    one is kept; it has no archetype link).
  - Special priorities (0x80000000 set): highest = first link + 8
    (default 1024), lowest = `(p·1016 − 1024)/1024` below the last
    positive one; with 0x40000000 the same below the archetype (−1024
    default). `RemoveObjMetaPropertyPrioritized` finds the link the
    same way, or by the exact priority.
  - Queries: `kTraitQueryDonors` is a `cPriLinkDonorQuery` over obj's
    MetaProp links (the empty object query, without `IDonorQuery`, when
    it has none), archetype a single-donor query, descendents the inverse
    links (abstract-abstract links, partition 0, first). The transitive
    types (0x80000000) search depth first over the same queries, with no
    visited set; the archetype and descendent ones start below obj, the
    donor one with obj itself.
  - Traits: uninherited (predicate only), inherited (the transitive donor
    query filtered by the predicate) or cached (the default). 1.37
    deletes traits through `cBaseTrait`, so the subclass destructors
    never run and their trait manager and cache references stay; the
    port does the same.
  - Donor cache (`IID_IDonorCache`, port GUID 0x318; its own aggregate
    member, no constraints): 16-byte entries (LRU links, then object,
    trait, donor and through as 16-bit values) in a hash set on (object,
    trait), 1024 entries by default (`trait_cache_size`,
    `trait_cache_flags`). 1.37 has no per-object index: flushing an
    object walks the LRU list. Concrete objects are cached only with
    flag 2; while flag 4 (loading) is set nothing is cached. The trait
    manager's `Notify` sets it on every load and clears it only on a
    post-load without partition bits.
  - The cached search (`cCachedTraitQuery`) keeps a frame per open object
    (object, intrinsic, its `kTraitQueryDonors` query, donor, through),
    stores each finished frame in the cache and, on a hit, yields the
    cached donor and goes on only below the direct donor it came through.
    Port guard: when that direct donor is no longer among the object's
    donors the frame ends (1.37 would read the object of a finished
    query).
  - A MetaProp link birth or death flushes the source and its heirs from
    the cache and calls the hierarchy listeners (kind 0 added, 1
    removed). `cCachedTrait::Touch(obj)` flushes only obj's heirs.
  - Port: `Init`/`End` release the `SymName` reference and the
    destination database that 1.37 keeps.
  - Left out: the structure description of the priority
    (`IStructDescTools`, editor), `bintrait` (inherited links; comes with
    its first user), `lnktrait` (editor).
  - Host test `tests/host/trait_test.cpp` (real object system, property,
    link and trait managers and donor cache; ASan clean) covers the root
    archetypes, archetype chains, metaproperties and special priorities,
    every query type, inherited values through cached, uncached and
    uninherited traits, the cache and the listener messages. With
    `THIEF_ROOT`, `dark.gam`/`miss1.mis` load 5934 MetaProp links (5552
    donors: 5434 archetypes, 118 metaproperties), and the `ModelName` and
    `HitPoints` donors of every object agree with a plain depth-first
    search in 34506 lookups (cold cache, warm cache, concrete objects
    cached).
- **Database files, file variables, quest data, difficulty** (`dbfile`,
  `filevar`, `quest`, `quesloop`, `questprp`, `drkdiff`; 2026-11-11,
  critical path step 1.7):
  - Partitions: mission 0x10000, map 0x20000, game system 0x40000,
    object partitions in bits 8..15. File types: MIS 0x11100, MAP
    0x20900, GAM 0x40200, everything 0x71F00. MIS and MAP share bit
    0x100, so `dbSaveTagFile` 0x0040ADF0 (`filetype & 0x20900`) writes
    no `MAP_FILE` for a mission saved alone; the port does the same.
  - `dbMergeLoadTagFile` 0x0040B210 goes through the parts
    {GAM "gamesys", MIS|MAP "mission"}. A part the file itself holds
    (`part & ~contents & 0xFFFF0000` == 0) is loaded from it. Otherwise
    the part's name block, or for the game system the mission header,
    names the file, found through `dbFind` 0x0040AB30 (save_dir, then
    load_path) or the file factory. A part that cannot be opened stops
    the load with 0. Each part gets a load and then a post-load message.
    `miss1.mis` loads `dark.gam` this way. The messages are
    `0 40201 40204 31901 31904 404 4`: the reset, the game system, the
    mission, kind 4 for the partitions no file had (0x400), and the
    final kind 4.
  - `dbLoadTagFile` calls `ISimManager::SuspendSim` (port GUID 0x319,
    only the interface) only when the sim manager is there.
  - Port guards: `dbLoad` 0x0040B010 with a file factory takes the
    current file's name from a buffer 1.37 never fills; the port uses
    the name it was given. `ReadMissionHeader` takes a NULL name.
  - The object system's loop client (static, 0x00425720, desc 0x006A8F08
    "Object system client", priority 0x4000) forwards database messages
    to `IObjectSystem::DatabaseNotify(msg | 0x80000000, file)`
    (0x00425890). It is not reconstructed yet (it comes with the game
    loop); `tests/host/dbfile_test.cpp` has a stand-in.
  - File variables: `sFileVarDesc` {file (mission, game system,
    campaign), tag, friendly name, type name, version, last good
    version, game}. `SetupFile` 0x00413320 skips a variable whose game
    is not config `game`, and a block older than the last good version.
    1.37 reads and writes the structure raw. The port adds a `dataops`
    layout to the descriptor and swaps through it. The client (desc
    0x006A2860 "File Variable Client", priority 0x1000) treats a message
    without partitions as mission | game system. Left out: campaign
    variables (`ICampaign`, registered on the application init message
    0x200000).
  - Quest data (port GUIDs `IID_IQuestData` 0x31B, iterator 0x31C):
    - Storage: a caseless string hash set (101 buckets) of nodes {name,
      value, type, subscribers}, and per object an open hash table to
      its nodes.
    - `Create` and `Set` always notify the subscribers, newest first,
      even when the value does not change. `Set` on a missing name makes
      a campaign entry. `SubscribeMsg` on a missing name makes the
      entry with value 0. A second subscribe is S_FALSE.
    - `Save` writes the entries of the type, and with the mission also
      the unknown-type ones.
    - The loop client (callback, "Quest Data System", 0x4000): a reset
      drops the mission entries and all subscriptions; load and save
      with the mission partition move `QUEST_DB` (version exactly 0.1,
      0x0043E580).
    - Port guards: the delete loops advance before they delete, and
      `Load` refuses name lengths ≤ 0 or > 1024.
    - The "QuestChange" script message is a stand-in until the script
      manager.
  - Quest variable properties (`IQuestVarProperty`, port GUID 0x31D,
    slots `Matches` 0x5C and `QueryAllMatches` 0x60; type "tQVarVal"):
    an int property that matches when bit `quest[qvar]` of its value is
    set. `CreateQuestVarProperty` 0x0043E9E0.
  - `drkdiff`: five such properties on "Difficulty" ("DiffDestroy",
    "DiffLock", "DiffClose", "DiffTurnOn", "DiffScript"; flags 0x11,
    list storage). `DarkPrepLevelForDifficulty` 0x0058D0D0 runs in this
    order:
    1. Destroys the matching concrete objects and their contents, with
       the object system locked.
    2. Sets each DiffLock object locked when it matches, unlocked when
       not.
    3. Closes or opens the DiffClose doors.
    4. Sends "TurnOn" or "TurnOff".
    5. Sends the difficulty to the DiffScript scripts.
    6. Walks `GOAL_STATE_n` from 0 while it exists, and sets a goal
       outside `GOAL_MIN_DIFF_n`/`GOAL_MAX_DIFF_n` to state 2 and
       invisible.

    Locks, doors, scripts and contents are stand-ins
    (`UnportedSim.cpp`). In `miss1.mis` only `P$DiffDestr` has data:
    object 215, value 4 (expert only).
  - Left out (editor): `save_world`, `load_file`, `load_gamesys`,
    `new_world`, `dispatch_noise`, the `process_difficulty` command.
  - Host test `tests/host/dbfile_test.cpp` (ASan clean; real loop
    manager and dispatcher, the database stack of steps 1.3–1.6) covers
    file variables, the quest database, the difficulty preparation and
    `dbSaveTagFile`. With `THIEF_ROOT`, `dbLoad("miss1.mis")` loads
    `dark.gam` and the mission (0x71B00). The test then checks:
    - 5934 MetaProp links. The blocks hold 5935; one `dark.gam` link
      from concrete object 1 is dropped, because object 1 does not exist
      yet while the game system loads (0x004ECEA0).
    - 233 concrete objects and the four `QUEST_DB` entries.
    - That difficulty 2 destroys object 215 and difficulty 0 keeps it.

## Property and relation registration (2026-11-11, critical path step 1.8)

Every property and relation whose blocks are in `dark.gam` or a
mission is registered before the files load. The ones whose module is
not reconstructed yet come from the stand-in table
`retro68/Dark/UnportedProps.cpp` (245 properties, 57 relations). Each
is made the way its module makes it in 1.37.

  - Method: a scan of Dromed.exe (scratchpad scripts, not in the
    repository) finds every `sPropertyDesc` whose name is a `P$` block
    of the files and every call that passes it to a creator.
    `re/scripts/PropertySites.java` (Ghidra post-script) lists the
    referencing functions of a descriptor, for checking single rows.
    The creator gives the kind (int, bool, float, label, vector,
    string, structure) and the store (the `impl` argument, list,
    hash, array or compact). For structures, the size and the field
    layout come from the type's `sStructDesc`.
  - `sStructDesc` in 1.37: name[32], size, flags, nfields, fields*.
    `sFieldDesc` is 64 bytes: name[32], type, size, offset, flags, min,
    max, datasize, data. Field types: 0 int, 1 bool, 2 short, 3 bits,
    4 enum, 5 string, 7 pointer, 9 vector, 10 float.
  - The block version of a property block is `(desc.version << 16) |
    ops version`. Fixed-size ops write their size. Ops with their own
    serializer write their own version: 1000 for PhysAttr, PhysControl,
    PhysPPlate, TransDoor, PGLaunchInfo, BashParams; 1001 for PhysType,
    PhysRope, RotDoor; 1005 for ParticleGroup.
  - `ProxBuildProp` 0x004B97F0 (dumbprox) makes a bool property at
    runtime (flags 0x10, list storage). `DrkPowerupInit` uses it for
    "Fungus" and "Blood".
  - Special cases from the scan:
    - `AmbientHacked` (60 bytes, desc 0x0069F1A0) and `Puppet` (16
      bytes, desc 0x006ADC58) have flags 0x15.
    - `CSArrow`, `CSProjectile` and `CSProperty` are labels in hash
      storage.
    - `LockCnt` is an int with flags 0x80.
    - `Scripts` is a 132-byte block: four names of 32 chars, then the
      "don't inherit" flag (desc 0x006B12E0, version 1).
    - `ExtraLight` (0x006A1648) and `Light` (0x006A74E0) have flags 0x11,
      so they are **not inherited**. The old stand-in reader
      (`UnportedObjects.cpp`) took ExtraLight from the archetypes too.
      Across the 17 missions, 85 objects light differently: the fire
      crystals (`firecry`) and two `expbeneg`. The real property system
      gives no ExtraLight for them, as the original does. The switch of
      the consumers (1.9) fixes this.
  - Relations: `sRelationDesc` {name[32], flags, version, oldest}. The
    data description is {type[32], size, flags, data_ops, layout (the
    port's)}. Relation flags are 2 transient, 4 directionless, 8 no
    edit. An `LD$` block starts with the ops version. `Receptron` (ops
    version 2) has 88-byte records and `arSrcDesc` (version 2) has
    108-byte records. 33 relations build their descriptor on the stack.
    For these, the table takes name, version and data size from the
    files, and their query cases are all four (a superset).
  - The relation keeps its `data_ops` pointer without a reference (the
    original's ops are static). The stand-in keeps its ops alive until
    `UnportedPropsTerm`.
  - Layouts: 168 structure properties have a complete layout from their
    `sdesc`. 77 have bytes no field describes ("gaps") or no `sdesc` at
    all. Most are AI responses, physics, tweqs, doors and particles,
    marked `// layout:` in the table. Their bytes stay as read
    (little-endian), so they still load and save unchanged. They get
    swapped once their module is reconstructed. The values the renderer
    reads are exact: Position, ModelName, Scale, RenderType, SelfIllum,
    ExtraLight and AnimLight.
  - Not in the table: properties the port's own modules make (SymName,
    DonorType, Transient, Immobile, the Diff* properties), MetaProp, and
    Firer's linked property (`CreateLinkedProperty` 0x004EEF60, with
    linkprop).
  - Host test `tests/host/props_test.cpp` (ASan clean, no leaks) runs
    `dbLoad` on all 17 missions with the real database stack, then
    compares with the files' bytes:
    - Every `P$`, `L$` and `LD$` block has a registered owner.
    - Every block entry has the property's size.
    - All 424,042 values of existing objects equal the file (int,
      bool, float, label, vector, string, block, quest variable).
    - All 156,822 links whose ends exist are loaded.
    - All 150,502 link data records equal the file.
    - The stand-in reader's objects get the same position, model,
      scale, render type and self-illumination through the properties
      and their donors. The only differences are the 85 ExtraLight
      objects above.

## The game on the real database (2026-11-11, critical path step 1.9)

  - `CoreEngineCreateObjects` (0x0041C5A0) creates the database's
    aggregate members in this order: property manager (call at
    0x0041C853), link manager, trait manager, object system, donor
    cache (0x0041C867). The loop manager comes before them and the
    quest data after them. The port's stand-in startup
    (`StandInCreateDatabase`, `Dark/Unported.cpp`) uses the same order,
    then runs the aggregate's init, `DarkDifficultyInit` and
    `UnportedPropsInit`. A stand-in base loop mode holds the object
    system, file variable and quest data clients until the game loop
    (step 2).
  - The object system's loop client (`Dark/objloop.cpp`, desc
    0x006A8F08: "Object system client", priority 0x4000, messages
    0x68F3C2, callback client) is only reconstructed for database
    messages (0x00425890). Left out for now: its application init (the
    property modules), the object references on reset and post load,
    and the physics ref resize.
  - Mission loop state kPrepMission (in `cMissionLoopClient::OnFrame`
    0x00591440): it deletes the quest variable `MISSION_COMPLETE` (string
    reference at 0x0059161A), then calls `DarkPrepLevelForDifficulty`
    (0x00591624). The New Game screen puts the difficulty into quest
    data as the campaign variable "Difficulty". The stand-in mission
    load does both around `dbLoad`.
  - The renderer's object list, the animated lights, the creatures'
    positions and the player start come from the property system
    (`Dark/UnportedObjProps.cpp`) in ascending object order. That is the
    order of the old reader, which went through the mission's
    `P$Position` block. `AnimLight` values are now in native byte order
    (litprop).
  - Training mission on the host: the database load takes 136 ms, then
    89 objects, 9 animated lights, 6 creatures and player start object
    5, the same as before. On normal difficulty, missions 2/4/15 draw
    5/11/13 fewer objects, because `DiffDestroy` removes 7/12/22
    positioned objects there. The old reader never prepared the
    difficulty.
  - Mac OS does not open a file a second time while it is open (Linux
    does). The stand-in mission load keeps `miss1.mis` open for the world
    rep and the textures, so it hands the open file to
    `dbLoadTagFile`. Calling `dbLoad` would open it again by name and
    fail ("db: cannot open miss1.mis").
  - Load time on the PowerBook (debug build, `-O2`): the database load
    takes 6.0 s, of which 4.8 s is `dark.gam` and 1.1 s the mission. The
    old tag file reader needed 0.3–0.6 s. Profile of the host (`-O2`,
    gprof over the 17 missions):
    - About a quarter of the time is `cObjectSystem::notify_obj`, which
      calls `cPropertyManager::Notify` for every object message, and
      that walks all 254 properties (30 million iterator steps).
    - Another 15 % is `LinksByObj::AddLink` (from/to query databases).

    The original works the same way. Making it faster is in docs/todo.md
    (Polish).
  - The host shots at the ten m3.3 positions are byte-identical to the
    old build at five positions. At the other five they differ by as
    much as two runs of the same build differ (animated creatures and
    lights).

## lgd3d on RAVE (2026-11-12, m4.1)

- 1.37's hardware frame (`portal_render_scene` 0x0054B470): the cells in
  view preload their lightmaps (`portal_preload_lightmaps`,
  `porthw_end_frame` 0x00554E80 uploads the changed atlases), then the
  cells are drawn back to front. Three orders: `draw_region` with
  `draw_surface_lgd3d` (0x0054ED90, texture and lightmap per polygon)
  unless `portal_true_two_pass`; else `draw_region_lgd3d` (0x0054DD40):
  `draw_surface_texture_only` (0x005508D0) for the cell's polygons and,
  without a z-buffer, `draw_surface_lightmap_only` (0x00551200) right
  after them; with a z-buffer (`g_zbuffer`) all cells' lightmaps after
  all textures (`draw_region_lightmap_only` 0x0054E100) with
  `lgd3d_set_zcompare(1)`, `set_zwrite(0)`. The terrain is drawn with the
  z compare off and z writes on. `g_multitexture` (device flag 0x10)
  takes `draw_surface_multitexture` instead.
- Lightmap blend: `lgd3d_blend_multiply(portal_hack_blend)`,
  `portal_hack_blend` (0x006EC358) = 3. `cD6States::SetAlphaModulateHack`
  (0x006204B0): source factor = table[mode & 3], destination factor =
  table[mode >> 2 & 3], table 0x007A2478 = D3DBLEND ZERO, ONE, SRCCOLOR,
  DESTCOLOR. So destination x source colour, a plain multiply; an 8-bit
  lightmap value 255 is full brightness. The default factors
  (`ResetDefaultAlphaModulate` 0x006205B0) are SRCALPHA, INVSRCALPHA.
- Texture coordinates (0x005508D0): from the polygon's mapping, u =
  (delta·U / U² ) · 2^(6 - wlog) + u_base / 4096 · 2^(6 - wlog) for
  orthogonal axes, the general solution otherwise; the mip level is
  `compute_mip`'s, one more while the texture is wider than 128. The
  lightmap (0x00551200): scale 2^(2 - wlog) of the 64x64 atlas, offset
  (lm_u0 - base_u) / 4 (constant 0x0068D078 = -0.25), lm_u0 = the
  element's column + 0.5 (`porthw_get_cached_lightmap` 0x00555780).
- `porthw_init` (0x00554F70): 2048 elements (16 bytes), 384 strips (12
  bytes), 32 textures (20 bytes), growing by a quarter.
- `lgd3d` vertices (`cD6Primitives::Trifan` 0x00626FF0): sx, sy (16.16)
  + 0x8000, clamped to the canvas clip, / 65536 + offset; z = z1 - w·z2
  clamped to 0..1, z1 = far / (far - near) - zbias, z2 = near · far /
  (far - near) (`lgd3d_set_znearfar` 0x0061D350); rhw = w. `SetZNearFar`
  (render.cpp) defaults: near 0.25, far 256 (0x006ADEC0).
- `ScrnInit3d` (scrnman.c 0x0044A320): device flags bit 0 z-buffer
  (`g_zbuffer_toggle`), bit 1 `lgd3d_spew`, bit 4 multi-texturing (from
  capability bit 0x200000), bit 7 must survive `lgd3d_init`;
  `lgd3d_set_chromakey(255, 0, 255)` after it; `fail_lgd3d_init` forces
  software.
- The port (RAVE in place of `IDirect3DDevice3`): one `kQATag_ZFunction`
  for compare and write (the ATI engine has no z-buffer mask, alpha test
  or chroma key: optional 0x3F07F2BE, optional2 0x1FD8); opaque 8-bit
  textures as CL8 bound to one colour table per palette slot,
  transparent ones (`BMF_TRANS`) as ARGB 1:5:5:5 with
  `kQABlend_Interpolate`; the multiply as `kQABlend_OpenGL` DST_COLOR,
  ZERO; the lightmap pass per cell with the z compare on. Polygons are
  clipped to the view volume in camera space (RAVE does not clip) and
  only rejected against the cell's region.
- **ATI engine, blend changes:** the engine queues triangles; a changed
  `kQATag_Blend` (or GL factor) reaches the ones still queued. Objects
  sent after a cell's lightmap pass were drawn multiplied onto the wall
  behind them, and single wall triangles came out dark. `QAFlush` before
  each change fixes it and is cheaper than `QASync` (34 against 38 ms
  per frame in the archery yard). `kQATag_ZSortedHint` 0 and the z
  compare alone did not. Not the cause, tested on the way: light above
  1, CL8 against 16-bit textures, mip levels, the z compare.
- PowerBook, 640x480, debug build, one camera turn: 33 / 34 / 32 ms per
  frame (start room, archery yard, chandelier hall) against 42 / 48 /
  42 ms in software (m3.3). 800x600: 48 ms RAVE, 64 ms software;
  1024x768: 75 ms RAVE, 98 ms software (start room). The 1024x768 draw
  context with z-buffer is created (4.7 MB of buffers).
- Against thiefref in Direct3D mode (archery yard, east hall, trees):
  the average colours are within 2 levels; the sky differs (the
  reference's Direct3D sky is not its software sky).

## RAVE and the screen size (2026-11-12)

- The software path scales the game's picture to the screen in the shell
  (`display_scale=fill`). RAVE draws into the screen's GDevice
  directly, so a 640x480 draw context sat 1:1 in the middle of the
  1024x768 LCD (at 192,144).
- Drawing RAVE at 1024x768 instead costs 75 ms per frame against 32–33 ms
  at 640x480 (m4_sizes), so the port does what 1.37's Direct3D does: a full
  screen display mode of the game's size. The Display Manager has 640x480
  (mode 44) and 800x600 (mode 45) in thousands of colours on the Lombard,
  and the LCD stretches them. The draw context is made after the switch, at
  0,0.
- The mode change moves the system pointer with the screen. Its motion
  events read as a mouse-look jump (the free camera pitched 36°), so the
  shell drops them and warps the pointer back to the game's position.
- The Display Manager also moves the full screen window when the mode
  changes. After going back from 640x480 to 1024x768 it stood at
  −384,−288, so the software picture appeared shifted up and left, partly
  off the screen. The shell now moves the window back to the screen's
  corner after restoring the desktop's mode.

## Water in hardware (2026-11-12, m4.2)

- `fam.crf` has two water families: `water` (transparent textures, index
  0 texels; the software modes) and `waterhw` (opaque, `BLIN`/`BLOUT`
  with frames `_1`…`_13`, `L4OUT`). The mission's TXLIST names
  `waterhw`; the software modes swap in `water` (m3.8). miss1 uses two
  water textures.
- `WaterColorSetupTextures` (h2ocolor.cpp) collects every water texture
  (`family_texture_is_water`, the ids up to `texmem_cur_max` and 247,
  248) with the colour and alpha of its texture object's WaterColor
  property, default 40, 50, 10 and 0.35, and calls
  `portal_setup_water_hack` (0x0054E910). It sets
  `pt_default_water_texture_flags` to transparent only when the screen
  mode is not hardware (mode flag 4).
- `portal_setup_water_hack`: per texture a 256-entry ARGB 4:4:4:4
  palette (0x0054EB60) from the texture's 8:8:8 palette; alpha =
  (int)(15 · alpha) << 12. A `BMF_TRANS` texture: texels opaque
  (0xF000), entry 0 the water colour at the water's alpha. An opaque
  texture: every entry at the water's alpha. The texture's `align` (all
  mip levels) becomes the entry's index, the old value is kept for the
  cleanup.
- A polygon with flag 0x10 (`draw_surface_texture_only` 0x005508D0): no
  lightmap; without a z-buffer drawn at once (0x0054FC20: fill type
  blend, `lgd3d_set_blend(1)`, `lgd3d_set_alpha_pal`, the fan), with one
  queued (0x0054FAE0: 256 polygons, 1024 points, callback
  `portal_queue_water_poly`) and drawn by `portal_render_water_polys`
  (0x0054EC00). u and v lose the floor of the first vertex' values;
  `hw_water_tex_scale` (0x006EC3E4) is 1.
- `cam_render_scene` (rendloop.c 0x0043FA00), hardware only: when the
  camera's cell has medium 2, the water bank's colour and alpha
  (`GetWaterBankForFlow` of the cell's flow group, sWaterRGBA: 3 bytes
  and a float) are mixed with the flash bomb's and the player fade's and
  drawn as one blended polygon over the picture (0x0043FC30). This is
  the hardware mode's underwater haze.
- Port: the palette entry is found by the bitmap (`align` stays the
  palette slot); a cell's surfaces are drawn after its objects with the
  z compare on. ARGB 4:4:4:4 textures with `kQABlend_Interpolate` work on
  the Rage LT Pro as in m0.3.
- PowerBook against thiefref (Direct3D): `pool_above`, `pool_under`,
  `pool_turn` within 4 levels of average colour. 28 ms per frame above
  the pool, 41 ms inside it.

## Input binder and head control (2026-11-12, critical path step 2.1, m3.11)

- The bindings come from the `.bnd` files only (`default.bnd` with its
  "game"/"all" lines, `dark.bnd` if present, `user.bnd`). Without them in
  the game root the binder loads nothing and every key is dead, with no
  error; the PowerBook's game root had none until 2026-11-12. The GOG
  tree's `Default.bnd` is NewDark's (it has "Newdark only" lines), which
  1.37 reads without harm: unknown commands go to the command system and
  fail there.
- `IInputBinder::ProcessCmd` lowers the command in place
  (`cIBVariableManager::Cmd` 0x006378C0 calls `_strlwr`): it needs a
  writable buffer, a string literal crashes.
- `lookcenter` (0x00417FD0) only zeroes the rotational velocity and
  calls `headmoveReset(cam, FALSE)` (0x0041A950), which starts the relax
  timer. `headmoveCheck` (0x0041AB00) then moves the camera's angle
  offset to level over `relax_len` (400 ms) through `headmoveRelax`
  (0x0041A850): each frame `ms / (relax_len - relax_time)` of the rest
  of the way, per angle the shorter way round (0x0041A8D0, 0x0041A910),
  the whole rest in the last frame. `headmoveReset(cam, TRUE)` levels at
  once. The pitch lives in that offset (playerHeadControl moves only the
  heading onto the body), so the port relaxes the head pitch.
- The host build's frames take 2–3 ms but the sim clock makes every sim
  frame at least 10 ms (`ClampFrameTime` 0x0044E1F0, as 1.37): on the host the player walks and
  looks about 3–4 times faster than real time. Rates are measured on the
  PowerBook only.
- thiefref's `hold KEY SECONDS` under Proton is too unsteady for rates
  (a 0.5 s hold of Right turned 196°, the next 1 s hold 2°);
  positions and end states (crouched eye height, lookcenter) compare
  well.

## Loop modes and the sim manager (2026-11-12, critical path step 2.2a, m3.12)

- A loop mode is a list of client IDs. When the dispatcher is built, an
  ID with a client factory becomes that client. An ID without one may
  name another mode, and that mode's clients take its place. An ID with
  neither is skipped without an error. Every dispatcher also gets the
  base mode's clients. So the 1.37 lists can name clients that are not
  reconstructed yet (AI, Sound, Schema, Room, …): they simply do not run.
- `cLoopMode` copies the client ID list when the mode is added. The
  first slot of the Base Mode (0x0069F948) and Game Mode (0x006A2DE8)
  lists is the game's own client mode, set by
  `BaseModeSetGameSpecClient`/`GameModeSetGameSpecClient`. Dark sets
  them in the init of its aggregate member "THE DARK PROJECT"
  (`CreateDarkStuff` 0x00592480). It is constrained **before**
  `IID_LoopApp`: if the loop app added the modes first, Dark's clients
  (Dark Sim, Dark Render, engfeat) would be missing from both modes, and
  `dark_init_game` would never run (no difficulty table, a crash on
  exit).
- 1.37's Base Mode: [Dark Base mode clients], Test, Base, ObjSys, AI,
  Player, PhysicsBase, WR, Schema, SimTime, Sound, ActReact, Room,
  Biped, RenderBase, Quest, AnimTxt, FileVar (DromEd's EditGeom and
  BrushList left out). Game Mode: [Dark Game mode clients], ScrnMan, UI,
  Game, Biped, AI, Player, Physics, SimLoop, Sound, Render, Schema. Dark
  Game mode clients = {Dark Sim, Dark Render}; Dark Base mode clients =
  {Dark Sim, engfeat's mode}.
- The frame order comes from the priorities and the constraints:
  Sim Time (priority 0x2000) first, then the screen manager, UI,
  Physics, Player, Dark Sim (`headmoveCheck`), Sim Loop, Render, Dark
  Render. The mouse look is applied after the physics, so it acts one
  frame later than in the old stand-in, as in 1.37.
- `CoreEngineAppInit` (0x0041CBE0): the loop manager's `DispatchInit`,
  then `kMsgAppInit` (0x200000) to all clients in forward order, then the
  binder's init and `InitIBVars`. `kMsgAppTerm` (0x400000) goes in
  reverse order.
- Sim manager (`IID_ISimManager`, aggregate member, priority 0x4000):
  messages Init 1, Term 2, Suspend 4, Resume 8. `StartSim` sends Init
  after nothing or a Term, Resume after a Suspend, and otherwise fails.
  `SuspendSim` sends only after Init or Resume. `StopSim` sends Term
  unless the last message was Term or none. The scripts hear Init and
  Resume before the listeners and Term and Suspend after them. A new
  listener goes to the front of the list. The `SIM_MAN` block (1.0)
  holds the last message; `SIM_TIME` (0.1) holds the sim time and the
  frame time (both 0 in `miss1.mis`). A database reset stops the sim and
  sets the clock to 0. The mission loop (0x00591683) calls `StartSim`
  before it pushes the game mode and `StopSim` after it.
- Sim time: each Begin Frame, the Sim Time client adds the frame's real
  time, clamped to 10–125 ms (`sim_min_frame`/`sim_max_frame`) and
  scaled. On the host (2–3 ms frames) the game runs faster than real
  time. On the PowerBook (about 100 ms per frame) the clamp rarely
  matters.
- Sim state flags: physics 0x1, time passes 0x8, game-specific 0x40,
  render 0x8000. The game mode sets all bits (0xFFFFFFFF) on entering
  and restores the old state on leaving.
- Port: the free camera (`ppc_fly`) moves without the player, so the
  physics, Dark Sim and UI clients skip their frame work while it flies
  (the UI's poll would move the pointer the camera reads). With Ctrl or
  Alt held, it ignores the letter keys (Ctrl+Alt+R is the renderer
  switch, R raises the camera).

## Startup chain and mission loop (2026-11-12, critical path step 2.2b, m3.13)

- `WinMain` (0x00652A60) splits the command line and calls `_AppMain`
  (0x005DB5E0): the application aggregate, `AppCreateObjects`
  (`CoreEngineCreateObjects`, then in DromEd the editor systems, then
  `GameSysCreate`), `atexit(AppOnExit)`, the aggregate's `Init`,
  `AppInit` (`CoreEngineAppInit`; DromEd chooses the edit or game mode
  unless a primordial mode is set already, then makes a new world), then
  `AppMain` (0x0066A160): `ILoop::Go(gPrimordialMode)`. `AppOnExit` calls
  `AppExit` (`dbReset`, the models freed, `CoreEngineAppExit`) and ends
  the aggregate.
- `dark_init_game` sets `gPrimordialMode` to the mission loop's mode.
  DromEd does this only with `start_metagame` or `play` in the config;
  the game always does it.
- "Game system init" (`GameSysCreate` 0x00415240, priority 0x4000,
  after the ui system's member "UI") runs `CommandInit` and the game's
  commands in its init. The command system therefore starts in the
  aggregate's init, not in `AppInit`.
- The mission loop's state is the campaign file variable `MISSLOOP`
  ("Mission Loop State", 1.0, game "dark"): mission, flags, current
  state, next state, next mission. `Reset` sets mission 1 and state 0.
  `Update`, after a load, runs the current state again. Each frame of the
  "Mission Loop Mode" (one client, priority 0x4000) runs one state. The
  next state is the one after it in the table at 0x0077F5B8: 0–13, then
  19, 14, 15, 16, 17. States:
  - 1: the intro (once, then `skip_intro` unless `always_play_intro`).
  - 2: the main menu.
  - 3: `StopSim`, `dbReset`, checkpoint.
  - 4: the metagame with `select_missions`.
  - 5: `miss_<n>` flags and `miss_<n>_next` from `missflag`; a skipped
    mission repeats 5 with the next mission.
  - 6: the briefing `B<nn>` unless `no_briefing`.
  - 7: the loading screen.
  - 8: `MISSION_COMPLETE` deleted, `DarkPrepLevelForDifficulty`,
    `PlayerCreate`, `DarkLootPrepMission`.
  - 9: the loadout unless `no_loadout`.
  - 10: `StartSim`, push the game mode.
  - 11: `StopSim`.
  - 12: `success.avi` or `death.avi` by `MISSION_COMPLETE`.
  - 13: the debriefing.
  - 19: a failed mission goes to 18 (restore the checkpoint, keeping the
    difficulty, then 3).
  - 14: the cutscene `CS<nn>` with `cutscene`.
  - 15: with `end`, mission 1 and the main menu; otherwise the next
    mission and sim time 0.
  - 16 → 17 → 3.
- `MissionLoopReset` (0x00591C90) stops the sim and sets the next state
  to the main menu (2), the sim reset (3) or the restore (18). The panels
  return with `UnwindToMissionLoop` (0x00591C60, also the `mission_loop`
  command). The New Game screen calls `SetNextMission`,
  `MissionLoopReset(1)` and `UnwindToMissionLoop`. The loading screen
  unwinds after its load, or resets to the main menu first.
  `cDarkGameSrv::EndMission` unwinds too.
- `SwitchTo…Mode(1)` pushes a panel's mode; 0 switches to it.
  `MoviePanel` (0x004BE9F0) pushes a movie mode and returns TRUE when the
  file is in `movie_path` (FALSE with `no_movies`).
  `PushMovieOrBookMode` falls back to the book mode with the config's
  `<name>_text_bg` or `default_text_bg`.
- Port: on the Mac, `ThiefPlatformShutdown` ran when `WinMain` returned,
  before the atexit handlers. Now it is an atexit handler registered
  before `WinMain`, so `AppOnExit` (registered later) runs first.
- Port: the panels now pump the window's messages between the mission
  loop's states. A test script's opening `wait` can end before the game
  mode starts. The game-mode scripts wait with `tick 1` for the first
  frame in which sim time passes.

## Script library (2026-11-28, critical path step 3.1)

`libsrc\script` (modules scrptman, scrobj, scrptmsg, persist, multparm,
smodinfo, nullsrv, scrptmod) in `retro68/Tech/script/`. Confirmed in
DromEd 1.37 (decompiled and disassembled); the darkengine tree (Thief 2)
only for names.

- `IScriptMan` slot order (vtable 0x0069A0F0): GameInit 0x0C, GameEnd,
  BeginScripts, EndScripts, SetModuleDatapath, AddModule, RemoveModule,
  ClearModules, ExposeService, GetService 0x30, GetFirstClass,
  GetNextClass, EndClassIter 0x3C (the same function as EndTraceIter),
  GetClass 0x40, SetObjScripts 0x44, ForgetObj, ForgetAllObjs,
  WantsMessage 0x50, SendMessage 0x54, KillTimedMessage 0x58,
  PumpMessages 0x5C, PostMessage 0x60, SetTimedMessage 0x64,
  SendMessage2 0x68, PostMessage2 0x6C (no flags argument in 1.37),
  SetTimedMessage2 0x70, IsScriptDataSet 0x74, Get/Set/ClearScriptData,
  AddTrace 0x84 … EndTraceIter 0xA4, SaveLoad 0xA8, PostLoad 0xAC.
  IScript: GetClassName 0x0C, ReceiveMessage(msg, reply, action) 0x10.
  IScriptModule: GetName 0x0C, GetFirstClass, GetNextClass,
  EndClassIter 0x18. `sScrClassDesc` { module, class, base, factory
  +0x0C }. IIDs are LG's (IScriptMan 0xCF at 0x0069A078, IScript 0xD0,
  IScriptModule 0xD4, INullScriptService 0xF2).
- `cScriptMan` (0x107 bytes, packed; aggregate priority 0x1000): the
  sending stack +0x10, the objects +0x18, "send Begin/EndScript" +0x2C,
  the BeginScript filter +0x30, "filter" +0x38, "in pump" +0x3C,
  services +0x40, data +0x54, Datapath +0x68, modules +0xAF, classes
  +0xB7, posted +0xCB, timed +0xD3, time function +0xDB, next timer ID
  +0xDF (1), deferred actions +0xE3, print function +0xEB, trace points
  +0xEF, trace line mask +0x103 (1). No `IScriptNet`, no proxies.
- `cMultiParm` is 8 bytes, value +0, type +4: 0 undefined, 1 int, 2
  float, 3 string, 4 vector (no object type); type ≥ 3 is malloc'ed.
- `sScrMsg` 0x38: IUnknown vtable, refs, sPersistent vtable +8, from
  +0x0C, to +0x10, message +0x14, time +0x18, flags +0x1C (1 sent, 2
  block), data/data2/data3 +0x20/+0x28/+0x30. `sScrTimerMsg` 0x3C, name
  (char *, never NULL) +0x38, message "Timer". `sScrTimedMsg` 0x18: msg
  +8, next time +0x0C, period +0x10 (0 = one shot), id +0x14.
  `sScrDatum` 0x18: object +4, class +8, name +0x0C, value +0x10.
- Hashes: objects by `HashPtr(id)`; classes and trace points by
  `HashStringCaseless`/`stricmp`; services by `HashGUID`; data by
  `HashString(name) ^ HashPtr(object)`, equal when object, name and class
  are (with case). Modules by `stricmp` of `GetName()` (the file name,
  e.g. `gen.osm`).
- Persistence (all little-endian): `PersistReadWrite` writes the type
  name in 32 bytes, then the fields. `sScrMsg`: int version 1, from,
  to, message (int length + chars), time, flags, data, data2, data3;
  `sScrTimerMsg` then int version 1 and the name. A multiparm: int type,
  then 4 bytes (int/float), a string, or 12 bytes (vector).
  `cScriptMan::SaveLoad` (0x0062FA00, the `SCRIPTSTATE` payload): int
  posted count + messages; int timed count + per timer next time,
  period, message, id; int data count + per datum (hash order) object,
  class, name, value (no type name, no version); int count of scripts
  without their BeginScript + per script class[32] and object; BOOL
  "send BeginScript".
- Dispatch: a message to an object goes to its scripts in list order
  (SetObjScripts' order); `kSMF_MsgBlock` stops it. `kScrObjIDAll` goes
  to every object in hash order. With no object at all SendMessage only
  sets the sent flag (no time). The message's object is pushed on the
  sending stack around each `ReceiveMessage`; SetObjScripts/ForgetObj
  of an object on it, and ForgetAllObjs while anything is on it, are
  deferred and run when the stack is empty (a static guard, no nesting).
  PumpMessages takes the time once, runs the deferred actions, then the
  due timed messages from the newest (a one shot is killed before it is
  sent, a periodic one gets now + period), then the messages posted
  before the pump in order. BeginScript/EndScript carry the time.
- SetObjScripts: the new object's scripts are made at once; a class kept
  keeps its flags (no second BeginScript); with the game running all
  objects' due BeginScripts go out (`DispatchBeginScriptsAll`), then
  the dropped classes get EndScript and lose their data. Returns the
  Connect result (S_FALSE when a class is not loaded).
- 1.37 behaviour the port keeps: `DoForgetObj` walks the posted
  messages forward and skips the one after each it deletes; ForgetAllObjs
  leaves messages and data of objects without scripts; SaveLoad's load
  reads the "need BeginScript" list but never fills the filter (it
  builds a tag and drops it), so after a load no script gets a
  BeginScript until `PostLoad`; GameInit exposes, Inits and Releases each
  service in one loop.
- 1.37 bugs the port does not copy: loading a vector multiparm reads
  into a stack copy of the freed old vector (the value is lost, the
  pointer dangles) — the port reads into a new vector (same 12 bytes);
  posted/timed messages left at a load are leaked — released; a datum
  key loaded twice leaks the new one — deleted; `LoadClasses` never ends
  the modules' class iteration — ended.
- Port: no .osm DLLs. `cScriptMan::LoadModule` (scrptmod.obj) finds a
  linked-in module registered with `ScriptModuleRegister("gen", init)`
  and calls its init as `_ScriptModuleInit@20` would be called (file
  name, manager, print function, allocator NULL). AddModule does no
  data path lookup. Tracing keeps the API and FindDebugFlags; nothing
  acts on the actions (editor debugger left out).

## Script system: the game's side (2026-11-28, critical path step 3.2)

Confirmed in DromEd 1.37 (decompiled and disassembled); the darkengine
tree only for names.

- The script manager is made in `CoreEngineCreateObjects` (0x0041C5A0),
  after `GameShellCreate`: `_ScriptManCreate(IID_IScriptMan, NULL,
  aggregate, GetSimTime, mprintf)`, so the timers run on sim time. The
  port does this in `StandInCreateObjects` (Unported.cpp) before
  `LoopManagerCreate`. Its print function goes to ThiefLog ("script: ").
- engfeat.obj: `EngineFeaturesCreate` (0x004BA470, called from
  `DarkInit` 0x00592480 after `BaseModeSetGameSpecClient`) adds the
  client factory (0x006C96A8: "Engine Features" 0x006C95A0 and "Engine
  Render Features") and the mode `LOOPID_EngineFeatClients` (0x333,
  0x006C96C0, named "Dark Base mode clients" in 1.37). The client
  (`LOOPID_EngineFeatures` 0x334, priority 0x4000, interests 0x0068F182:
  end, normal/pause frame, mode messages, database, app init/term)
  runs before SimFinish (frames), before AI and after ObjSys (app
  init/term), after ObjSys (database).
  - `EngineFeaturesInit` (0x004BA050, kMsgAppInit): `CreateScriptProp`
    first, ~30 other feature inits, the sim listener (0x004BA230,
    descriptor 0x006C9590, Init|Resume|Suspend, an empty handler
    0x0055FC20), then `IScriptMan::GameInit` (slot 0x0C) last.
  - `EngineFeaturesTerm` (0x004BA190, kMsgAppTerm): the terms, then
    `GameEnd` (0x10) and Release; the receive function (0x004BA2B0) then
    removes the factory.
  - Normal frame with `kSimGameSpec`: `EngineFeaturesUpdateSimFrame`
    (0x004BA260): `PumpMessages` (0x5C), then tweqs, self lit, shadows.
  - Database (0x004BA340), mission partition only: load →
    `ScriptStateLoad`, save → `ScriptStateSave`, post-load →
    `IScriptMan::PostLoad` (0xAC) between the lock rebuild and the
    player's weapon.
- simman.obj `cSimMan::SendMsg` (0x0044D6A0) inlines the script part
  twice: on Init/Resume before the listeners `BeginScripts` (0x14), on
  Init also an `sSimMsg` ("Sim", starting TRUE) to every concrete object
  through `SendMessage` (0x54); on Term/Suspend after the listeners the
  same message with starting FALSE (Term only), then `EndScripts`
  (0x18). `sSimMsg` is 0x3C bytes, `starting` +0x38, persistence
  (0x0044DC00): the sScrMsg, int version 1, the BOOL.
- scrptprp.obj, `P$Scripts` ("Scripts", IID_IScriptProperty 0x348):
  `sScriptProp` 0x84 bytes, four 32-byte class names and a BOOL "Don't
  Inherit" (+0x80). Sparse-hash store, `cClassDataOps` (zero-new).
  An object's scripts (`rebuild_obj_scripts` 0x0044BED0): its donors
  from the nearest (`GetAllDonors`), each value's non-empty names
  appended (`add_scripts_to_array` 0x0044BE50), stopping after the
  first value with no_inherit; non-empty → `SetObjScripts` (0x44),
  empty → `ForgetObj` (0x48). A change of a value or the hierarchy
  (`HierarchyListener` 0x0044C600 through `ITraitManager::Listen`)
  rebuilds the object if concrete and each concrete heir
  (`rebuild_all_scripts` 0x0044BF80); `OnListenMsg` (0x0044C650) on
  unset also forgets the object. `Notify` (0x0044C6C0): object create /
  delete → an sScrMsg "Create" / "Destroy"; reset → drop the modules,
  `ForgetAllObjs`, `ClearModules`, `EndScripts`; mission load/save →
  the "ScrModules" block (version 1.1, accepted when OpenBlock ≥ 0): a
  list of 128-byte module names to the end of the block, each through
  `AddModule` (0x0044BFE0: the list keeps each name once, newest
  first, and calls IScriptMan::AddModule 0x20). `CreateScriptProp`
  (0x0044CB00) also sets the modules' data path from the config's
  `script_module_path` (`SetModuleDatapath` 0x1C).
- scrptst.obj: block "SCRIPTSTATE", version 1.2. Save (0x0044D3B0) and
  load (0x0044D420, exactly 1.2) pass a Move function (0x0044D400) to
  `IScriptMan::SaveLoad` (0xA8). The load calls `ForgetAllObjs` inside
  SaveLoad; the property's post-load pass (kListenPropLoad) sets the
  scripts again before `PostLoad`.
- The other senders: `cQuestDataNode::SendMsgs` (0x0043CBC0) sends an
  `sQuestMsg` ("QuestChange", 0x44 bytes: name +0x38, old +0x3C, new
  +0x40; quesscpt.obj, persistence 0x005CD060 writes only the base and
  version 1); drkdiff `TurnOnObjects` (0x0058D2E0) "TurnOn"/"TurnOff"
  and `TellScripts` (0x0058D470) an sDiffScrMsg "Difficulty" (+0x38).
- Training mission (miss1.mis): ScrModules names only `miss01`; dark.gam
  has no ScrModules block; the gen classes are compiled into miss01.osm
  ("OSM framework and modules"). 100 concrete objects
  carry 149 scripts of 47 classes. SCRIPTSTATE is 8259 bytes with 25
  posted `sSchemaDoneMsg` (schema messages, step 7).
- Port deviations: SaveLoad stops (E_FAIL) at a posted or timed message
  of an unregistered type instead of reading on into garbage (1.37 has
  every type registered); for miss1.mis the load now ends after 36
  bytes. ScriptStateLoad closes a block of another version (1.37 leaves
  it open). LoadModules NUL-terminates each 128-byte name.

## OSM framework and modules (2026-11-28, critical path step 3.3/3.4)

Confirmed in DromEd 1.37 and miss01.osm/gen.osm (decompiled and
disassembled); the darkengine tree only for names. Function list:
`re/symbols/osm_functions.csv`.

- How the training gets its classes: only miss01.osm. The only callers
  of `cScriptProp::AddModule` (0x0044BFE0) are the ScrModules load and
  the editor's `script_load` command (static 0x0044C940, call at
  0x0044C95F, file dialog 0x0044C990). The config has
  `script_module_path` but no module list; dark.gam has no ScrModules
  block; miss1.mis names only `miss01`. gen.osm is not loaded for the
  training: miss01.osm compiles gen.scr in (its first 139 classes are
  gen.osm's 139, same order), then miss01.scr, victory.scr and
  evidence.scr (30 more; 169 in all). The string "thief\convict.osm"
  in DromEd is only the CD check's file (`CheckForBigFile`, drkchkcd).
- miss01.osm exports only `_ScriptModuleInit@20` (0x1003FB3B) and imports
  nothing from other modules. The init gets the allocator's
  IDebugMalloc, sets the module's `g_pScriptMan`, runs the CRT init
  (static constructors: one `cScriptClassInstaller(name, base,
  factory)` per class, 0x100033B0 → `cScriptModule::AddClass`
  0x100033F0, and the service globals `Object`, `Link`, `Data`, ... =
  `GetService(IID)`, released by `cXServiceReleaser` at unload), names
  the module after the file (`SetName` 0x10001E40, 255 characters at
  +0x10), keeps the print function and returns the module (+ TRUE).
- cScriptModule (scrptbas.h): `cDynArray<sScrClassDesc>` +0x08 (module
  name pointer, class, base, factory), the name +0x10. The class
  iterator is an index in the caller's `tScrIter` (GetFirstClass
  0x100019C0 NULL when empty, GetNextClass 0x10001A10, EndClassIter
  0x10001A60 empty).
- cScript (0x10 bytes: vtable, references, `self` +0x08, `m_time`
  +0x0C). vtable: QI, AddRef, Release, GetClassName 0x0C,
  ReceiveMessage 0x10, dtor 0x14, OnFinalRelease 0x18, OnMessage_ 0x1C,
  OnBeginScript_ 0x20, OnEndScript_ 0x24, OnTimer_ 0x28, DoAddMsgMaps
  0x2C. A factory (`MakeRootScript` 0x1004049E) news the class and
  calls `Init` (0x10002150): when the class name is not in
  `gm_Mapped` (case sensitive) it runs `DoAddMsgMaps` and adds a
  strdup of the name. `AddMsgMapEntry` (0x10002400) keys the shared
  `gm_MsgMap` by {GetClassName(), message}, a new 0x0C entry {class,
  strdup(message), router} or the router replaced; the router is a
  member function pointer. Hash 0x1002B090 = HashStringCaseless(message)
  ^ HashString(class); IsEqual 0x1002B030 = strcmp(class) and
  stricmp(message). `ReceiveMessage` (0x10002220): looks the message
  up, sets m_time = msg->time, prints "Breaking: ..." and int3 for
  kBreak or "Script %s on object %d getting %s." for kSpew, then the
  router or OnMessage_, and returns 0. cScript maps BeginScript,
  EndScript, Timer (0x100023B0).
- cScr_EngineRootScript (engscrpt.h; ctor 0x100021B0, not registered in
  any module) maps 29 engine messages (0x10002B30) to empty virtual
  handlers 0x30..0xA0; cScr_RootScript ("RootScript", drkscrpt.h,
  first class of both modules, base "EngineRootScript") adds Damage,
  Slain, ReportMessage, Difficulty (0x100034F0, handlers 0xA4..0xB0).
- JAccuse (gen.scr, base RootScript, OnSlain_ 0x10017CC0): with the
  player = `Object.Named("Player")`, it accuses when the player is
  CulpableFor itself, or the culprit (+0x38 of the 0x40-byte sSlayMsg)
  is the player, or a non-zero culprit the player is CulpableFor; then
  posts "J'Accuse" (three empty parms) from itself to the player.
- Services (each a static cCTUnaggregated in DromEd; Init 0x0C, End
  0x10, then): Object (vtable 0x006852D0, IID 0xDF), Link (0x00685130,
  0xEE), LinkTools (0x006851C0, 0xEF), Data (0x00684F70, 0x1A0), Quest
  (0x00685490, 0x152), Debug (0x006850C0, 0xD7), Property (0x006853C0,
  0xDA; Add/Remove/CopyFrom return S_FALSE for object 0, E_FAIL for an
  unknown property, else S_OK whatever the property returned).
  Slot lists in the headers (`retro68/Dark/*scrpt*.h`, `datascrs.h`).
- Darkengine tree vs. 1.37: the tree's gen.scr matches the class list
  but 1.37's miss01.osm has gen built in, which the tree's makefiles do
  not show; PartnerPortTrigger (one object of the training) is in
  neither gen.osm nor miss01.osm of 1.37, so its script is missing in
  the original too.
- Port: `retro68/Osm/` (scrptbas, engrootscr, drkscrpt, gen, miss01).
  Both modules are registered (`ScriptModuleRegister` "gen" and
  "miss01") and share the class code; their tables list only the
  reconstructed classes in 1.37's order. The services are taken with
  the first loaded module and released with the last (1.37: per DLL).
  Deviations: kBreak prints but does not break; the message map is
  never freed (the engine's shutdown sends EndScript after the
  program's statics are gone); service methods whose systems are not
  ported log once ("script service: ... is not ported yet") and return
  a neutral value; no reconstructed class calls one. Host run m3_11:
  "the mission names 1 script modules, 1 loaded", 46 classes missing
  (JAccuse x4 now made), JAccuse gets BeginScript and Sim at the start.

## Rooms (2026-11-28, critical path step 3, rooms)

Confirmed in DromEd 1.37 (roomloop, roomcore, rooms, room, rportal,
roomutil, rooscrpt; decompiled and disassembled) and miss01.osm; the
darkengine tree only for names. Format: `re/formats/roomdb.md`.

- Loop client "Room System" (descriptor 0x006CF2B8, LOOPID_Room,
  priority 0x4000, interests End, frames, database, AppInit, AppTerm;
  before SimFinish (frames), DarkSim (database), Schema (init/term);
  after AI (database, init/term), ObjSys (init/term); entry 20 of the
  application's client list 0x006A7CA0). Receive 0x004D1240: frames →
  ApplyPropSounds (sound propagation); database 0x004D1330; AppInit:
  InitRooms, InitRoomEAX, SoundPropagationInit, InitAIRoomDatabase, the
  Acoustics/Ambient/RoomGrav properties, an object listener (0x004D1550:
  a deleted object leaves its room) and a sim listener (desc 0x006CF2A8,
  kSimInit → InitObjRooms); AppTerm the reverse.
- Database message: Reset → ResetRoomEAX, SoundPropagationReset,
  ClearRooms, ResetAIRoomDatabase. Load (concrete partition): ROOM_DB
  {0,4} (LoadRooms: s32 flag, then cRooms::Read; the flag is TRUE
  afterwards), AI_ROOM_DB {0,5}, ROOM_EAX {0,1}. Save when the partition
  is all concrete objects or the terrain. Default and PostLoad
  (concrete): PostLoadRooms (the watch lists emptied, then FindObjRoom
  for every concrete object with a Position).
- Per frame: InitRooms registers a position listener (0x004D03D0); for
  every object whose position changed, ObjPosSynchronize calls
  `cRooms::UpdateRoomData` (0x004D3410). An object with a room is
  followed through its portals: first the far room of a portal whose
  plane the point is beyond (dist > 1e-4) and that contains the point;
  else, when the point left the room, a neighbour that contains it or a
  neighbour's neighbour (not the room itself; two transitions). Nothing
  found: SetObjRoom(NULL), no exit message. An object without a room
  gets FindObjRoom (RoomFromPoint over all rooms), no enter message.
  Contained objects (IContainSys) make the same transitions.
- RoomFromPoint (0x004D3CD0): up to 8 rooms that contain the point
  (more: CriticalMsg, NULL). Of two, the one with fewer portals looks
  for its portal to the other (none: NULL, "room_portal_warn"); the
  point's side of that plane picks. The pair is chosen once before the
  loop (registers cleared at 0x004D3DBB), so with three or more the same
  decision repeats; the first remaining candidate is returned.
- FindObjRoom (0x004D40B0): no room → SetObjRoom(NULL), FALSE. A new
  room: out of the old room's watch lists, SetObjRoom (into the new
  one's), and for an object with physics PhysSetGravity(gravity *
  GetRoomGravity(room object)) (RoomGrav int property * 0.01, default
  1.0; miss1's P$RoomGrav is empty).
- UpdateObjRoom (0x004D3890): the watch lists follow the object; when
  the room objects differ: transition callbacks, the portal callbacks
  (key from<<16|to), enter and exit callbacks, SendRoomMessages; then
  the table is set. No automap call in 1.37.
- SendRoomMessages (0x004D3150, from, to, moving object): type player
  (moving == gPlayerObj, non-zero), else ObjIsAI ? creature : object.
  Always three sRoomMsg, no checks for object 0: the exit message
  (names 0x006CFDA0 + type*8 + 4) to `from`, transition 1; the enter
  message (names[type][0]) to `to`, transition 0; "ObjRoomTransit" to
  the moving object, transition 2; all with SendMessage(msg, NULL).
  sRoomMsg (0x4C): from +0x38, to +0x3C, move +0x40, type +0x44 (0
  player, 1 remote player, 2 creature, 3 object, 4 null default),
  transition +0x48; persistence 0x004D5F60 writes the sScrMsg, version
  1, to, from, move, type, transition.
- InitObjRooms (0x004D0640): FindObjRoom for every positioned object,
  and for one found SendRoomMessages(0, room object, obj).
- cRooms (0x90): rooms +0, object table +8 (Read also maps each room's
  object to its room, the last one wins), portals +0x24, callback tables
  +0x2C/+0x48/+0x64, transitions +0x80, watches +0x88 (the constructor
  adds watch 0 = every object). cRoom (0x8A packed) and cRoomPortal
  (0x38): `re/formats/roomdb.md`, room.h, rportal.h. SetObjRoom
  (0x004D4380) only for obj > 0; to NULL removes the object from all of
  the old room's lists.
- miss01.osm "Room" (gen index 2; ctor 0x10003B10, DoAddMsgMaps
  0x10003C60): maps the nine room messages to empty handlers (vtable
  0xB4..0xD4). PartnerPortController (base Room, ctor 0x10029480):
  OnSim_ starting → data PlayerIsInMe 0, State 0; "CloseNow" (OnMessage_,
  stricmp) → State 1 and Update; PlayerRoomEnter/Exit → PlayerIsInMe
  1/0 and Update; Update (vtable 0xD8, 0x100294B0): State == 1 and the
  player out → PostMessage "TurnOff" to Object.Named("PartnerPortcullis").
  cScript::GetData 0x10005780 / SetData 0x10004EC0: tag {self,
  GetClassName(), name} to IScriptMan GetScriptData (0x78) /
  SetScriptData (0x7C).
- Port: all of the above except the sound propagation, room EAX, AI
  room database, the callback tables (no user), contained objects (no
  containment), the gravity factor (no per-object gravity; 1.0 in the
  training) and the spew output. ObjIsAI is a stand-in (FALSE).
  PostLoadRooms empties every list a room has (1.37: those of its two
  watches; the port has one, so the sound's list from the file would
  stay stale otherwise). The move function swaps 2- and 4-byte
  elements; distances between portal centers are only read (1.37
  computes them in AddPortal and then reads the file's over them). Host
  run: "rooms: 87 rooms, 270 portals" at the load; the start is room 56
  (object 64 "Library"); walking out of the start room 56 → 57 → 58 → 0
  (objects 64, 64, 65, 22); PartnerPortController (objects 79, 83) gets
  BeginScript, Sim, ObjectRoomEnter and ObjRoomTransit at the start. In
  the port the player is created after the room system's sim listener
  ran (the player's sim listener comes later), so it gets no room
  messages from InitObjRooms and its first room comes from FindObjRoom
  without an enter message; whether 1.37's listener order is the same
  is open (docs/todo.md).

## Structure descriptions (sdesc) (2026-11-28, critical path step 3.3)

- `sdesc.obj` (tech `libsrc\sdesc`, C) and `sdestool.obj` (C++).
  `sFieldDesc` is 0x40 bytes: name[32], type +0x20, size +0x24, offset
  +0x28, flags +0x2C (0x20 unsigned, 0x40 hex), min +0x30, max +0x34,
  datasize +0x38, data +0x3C (names for enum/bits). `sStructDesc` 0x30:
  name[32], size +0x20, flags +0x24, nfields +0x28, fields +0x2C.
- 1.37 has 13 field types: Int 0, Bool 1, Short 2, Bits 3, Enum 4,
  String 5, StringPtr 6, VoidPtr 7, Point 8, Vector 9, Float 10, Fix 11,
  FixVec 12 (later engines have more). The handler tables: to text
  0x007A80F8, from text 0x007A80C0, one pair per type.
  StructDescFindField 0x00634B10 (caseless), sd_cast_to_long 0x00634B60
  (sizes 1/2/4, signed unless flag 0x20), sd_stuff_from_long 0x00634BD0,
  StructFieldToString 0x00635540, StructStringToField 0x00635590,
  StructDescIsSimple 0x00635680 (one field). Bool text TRUE/FALSE, parse
  by prefix t/y/true/yes/on; bits joined by ", " ("[None]"); floats
  "%0.2f".
- IStructDescTools (IID 0xBD) slots: GetFieldNamed 0x0C, ParseField 0x10,
  UnparseField 0x14, IsSimple 0x18, ParseSimple 0x1C, UnparseSimple 0x20,
  ParseFull 0x24, UnparseFull 0x28, Dump 0x2C, SetIntegral 0x30,
  GetIntegral 0x34, Lookup 0x38, Register 0x3C, ClearRegistry 0x40. The
  registry is a hash by type name. SdescToolsCreate 0x00634610 is called
  in AppCreateObjects 0x00543060.
- Registered descriptors: PropertyInterfacesInit 0x004F2610 (called from
  objloop's AppInit, 0x00425808, before ObjPosInit) registers BOOL, int,
  float, Label and Vector. lockprop's KeyInfoInit 0x004BD260 registers
  sKeyInfo (0x006CA2E0): 4 bytes packed, MasterBit Bool size 1 off 0,
  RegionMask Bits size 2 off 1 (unsigned), LockID Int size 1 off 3
  (unsigned) - the "bwb" layout. drklinks' ScriptParams relation
  (table 0x0077EC18, entry 0x0077ED2C) has data type "Label", 16 bytes.
- sdesparm 0x004CC970 GetParmFromField: Int/Short/Bits/Enum/Fix give an
  int (GetIntegral), Bool 0/1, Vector and Float are copied, every other
  type is the field's text (UnparseField into max(size, 64) bytes).
  SetFieldFromParm 0x004CCBA0 the reverse; FillStructFromParams
  0x004CCDA0. The tools accessor 0x004CCB80.
- propscpt: Get 0x004CB770, Set with field 0x004CBD40, SetSimple
  0x004CBD10 (Set with field NULL). The property's DescribeType()->type
  names the sdesc; without one a string property goes through
  IStringProperty. A NULL field needs a one-field description (else
  CriticalMsg). The value comes from the store (GetOps, GetCopy/
  ReleaseCopy) of the object or its donor (IsSimplyRelevant, the trait's
  donor); Set writes the store's copy back and Touches the property.
  1.37's cProperty::QueryInterface (e.g. 0x00419550) hands out a
  delegating store at +0xAC for IPropertyStore; the port hands out the
  store itself.
- linkscpt: link::GetData 0x004C9A20, link::SetData 0x004C9BB0 through
  the relation's DescribeData()->type; LinkTools LinkGetData 0x004CA850
  and LinkSetData 0x004CA880 call them (link manager 0x004C9A00, tools
  0x004C9B90).
- Port: property and link data are kept in the x86 field layout with
  fields in host order (DataOpsSwapLE swaps them on load/save), so the
  descriptors' offsets apply as they are; the handlers copy with memcpy.
  Not ported (log once): ParseSimple, UnparseSimple, ParseFull,
  UnparseFull, Dump.
- Host check: ScriptParams data reads "Coordinator" on the training's
  RoomReporter rooms (65 -> 68, 30 -> 73, 35 -> 53), DoorLocker's
  Property.SetSimple(door 110, "Locked", 1) reads back 1.

## Game strings (2026-11-28, critical path step 3.3)

- `gamestr.obj` (`src\framewrk`; IID_IGameStrings 0x194), slots
  FetchString 0x0C, RegisterProp 0x10, FetchObjString 0x14, then the
  editor tools DumpProp, LoadProp, StripProp, ModernizeProp.
  GameStringsCreate 0x00415E00 (a caseless hash of tables, 0x65) is
  called in CoreEngineCreateObjects after QuestDataCreate.
- FetchString 0x00415F20 (table, name, default, relpath = "strings"):
  the default when name is NULL or empty or the table or the string is
  missing; else the resource manager binds table/"String" in relpath
  and StringLock gives the text.
- RegisterProp 0x00416040: a table named after a string property;
  namedesc's creators register GameName as "objnames" and GameDesc as
  "objdescs". FetchObjString 0x00416150: the object's value (inherited)
  is parsed by ParsePropString 0x00416820 as `name: "text"` (no colon:
  all of it is the name; text between the first two quotes after the
  colon). Without a value the name is the object's name, else its
  archetype's ("" when neither has one), made a string name by
  SafetyPupSays 0x00415D40 ('#' -> 'p', '-' -> 'n', ' ' -> '_'). The
  table's string of that name wins over the value's text.
- Data.GetString 0x004C8B50 and GetObjString 0x004C8BD0 call them.
- The .str parser (resstr.obj): re/formats/str.md.
- Data: strings.crf in `res` holds MISSFLAG.STR, PLAYCMD.STR and
  `german\` OBJDESCS, PLAYHINT, PLAYACT, PLAYINPT, SCRCONV, TITLES,
  OBJNAMES; the config's `language german` picks the substorage first.
- Port: no resource manager yet; StandInBindStringRes (UnportedPanels)
  opens "<relpath>.crf" through resname_base, tries the language's
  substorage, then the root, parses the .STR once and keeps it. 1.37
  binds a registered table with no path; the port looks in "strings".
  Strings come back as cScrStr (1.37 cAnsiStr). Host check: PLAYHINT's
  NewGoal comes back, a missing name gives the default; objects 14, 40,
  48 and 49 get their German names (and 14, 40 their descriptions)
  through GameName/GameDesc; OBJNAMES gives 124 strings (125 entries,
  one name twice), OBJDESCS 30, PLAYHINT 5, PLAYACT 10, PLAYCMD 10,
  MISSFLAG 24.

## Doors (2026-11-28, critical path step 4.2)

- Properties (`doorprop.obj`): "RotDoor" (cRotDoorOps version 1001,
  110 bytes) and "TransDoor" (cTransDoorOps 1000, 94 bytes), flags
  0x11, list stores; layout in `Dark/doorprop.h` (status +0x14, the base
  positions, room1/room2, RotDoor's clockwise and, from 1001, the
  closed/open facings). RotDoorPropertyInit 0x004B7BF0 /
  TransDoorPropertyInit 0x004B8320 run in EngineFeaturesInit;
  GetDoorProperty 0x004B7A60 tries RotDoor, then TransDoor.
- Status 0 closed, 1 open, 2 closing, 3 opening, 4 halted (5: no door,
  GetDoorState of the service). Door messages (`drscrpt.obj`, sDoorMsg,
  persisted as the sScrMsg, version 1, ActionType): "DoorOpen" 0,
  "DoorClose" 1, "DoorOpening" 2, "DoorClosing" 3, "DoorHalt" 4, sent at
  once (IScriptMan::SendMessage) by SendDoorMessages 0x004B5EE0 with
  the previous action.
- Listeners: RotDoorListener 0x004B7E90 is ignored while rot_door_lock
  is set (the door code sets its own values with it); a load of a door
  that is not closed only puts the angle limits back; a Set without
  Modify takes the defaults, then UpdateDoorPhysics and UpdateDoorBrush;
  a Modify clamps axis/status, normalizes the angles, UpdateDoorPhysics
  and GenerateBaseDoorLocations. TransDoorListener 0x004B85C0: no model
  gives a default OBB; a load puts the trans limits back; Set and Modify
  as above, without a lock flag, so the door's own Sets (start, stop,
  halt) put the trans limits back from where the door is.
- Motion (`doorphys.obj`): DoorStartOpening 0x004B6650 /
  DoorStartClosing 0x004B6810 give the model a velocity control: a
  RotDoor turns about its axis in its base frame (base_speed rad/s,
  clockwise negative), a TransDoor slides along the model's axis
  (base_speed units/s, towards open or closed). The model stops at a
  limit: AddAngleLimit 0x00519D90 (normal = cross(rot(axis, deg) ·
  ref, axis), ref the x axis unless the axis is x) is hit when the
  reference axis crosses the plane; AddTransLimit 0x00519A30 (normal
  from the limit to the location, d = n·limit) when n·loc − d < 0. The
  callbacks (RotDoorOpenCallback 0x004B5D90 etc.) snap the door to its
  base open/closed facing and location, set the status, send the
  message, and stop it (rot: hard_limits). DoorPhysActivate 0x004B69A0
  (toggle: open from closed/closing/halted, close from open/opening);
  DoorPhysAbort 0x004B6AD0 halts a moving door (velocities 0, DoorHalt).
- GenerateBaseDoorLocations 0x004B7000: a RotDoor turns about its centre
  of gravity (the pivot loc − R·cog stays), so the open/closed location
  is base_loc + R_base·R_rel·cog − R_base·cog; the rel angle is nudged
  by one angle unit towards the inside of the swing (DegToAng truncates).
  A TransDoor (closed or open only) moves the other location by
  R·e_axis·(open − closed). UpdateDoorPhysics 0x004B6CF0: kPMF_Door, loc
  and rot control when there is no PhysControl, a RotDoor on axis 2
  without PhysAttr gets cog.x = edge.x / 2 (the hinge at the edge).
- Service `Door` (IID 0xF6): CloseDoor 0x004C93B0 (TRUE when it starts
  closing), OpenDoor 0x004C9400 (always FALSE), GetDoorState 0x004C9440,
  ToggleDoor 0x004C9470. `Locked` (0xFB): IsLocked 0x004BE7A0 →
  ObjSelfLocked 0x004BE040.
- Scripts (miss01.osm, gen's classes): Door routes the five messages;
  StdDoor opens on TurnOn/Open, closes on TurnOff/Close, toggles on
  FrobWorldEnd unless locked and closed (reject schema), follows
  NowLocked/NowUnlocked, keeps its ScriptParams "Double" links in step
  (SynchUp), plays "Event StateChange, OpenState X, OldOpenState Y" on
  each message; ToggleDoor toggles on TurnOn and TurnOff; Lock sets
  Locked on TurnOn/Lock and clears it on TurnOff/Unlock.
  TrainingTest (State 0/1/2, CheckForStart/Failure/Success, the next
  test by ScriptParams "Preceeds" unlocked on success); IntroTest posts
  SimStart to itself at the sim's start, greets (VoiceOver INTRO_GREET,
  INTRO_GENERAL to VOManager) and 12 s later posts TurnOn to IntroDoor
  (object 110). DoorReporter flushes the voice overs and posts DoorOpen
  to its coordinator when it starts to open.
- Port: the door's motion runs in phcore's PhysicsFrame (MoveObjModels:
  only the models in the moving list, at most 32); a door whose new
  pose would overlap the player halts (DoorPhysAbort) instead of 1.37's
  pushing and contacts; phref keeps per-cell lists and refiles a moved
  model (PhysRefUpdate); the renderer follows through an ObjPos
  listener (UnportedObjProps.cpp → rendobj_object_moved). Left out:
  door sounds (schemas, step 7), sound/vision blocking and
  GenerateDoorRooms (logged once), the lock system (IsLocked reads the
  object's own Locked, no LockCnt/Lock links, no NowLocked messages),
  door slamming, pushing objects, DisplayKeymapping.
- Door 61 (cross room) is a RotDoor with the low gate model "gatesm"
  (edges 3.50 × 0.25 × 4.00, centre z 2.0): its top is below eye level,
  so from x −31 it looks like a box on the floor; the reference shows
  the same (it is not a facing bug).
- Host (tests/autotest/m4_doors.txt): door 110 (TransDoor, axis 0,
  closed 0, open −3.88) opens 12 s sim time after the start to y −3.88;
  from (15, 0) it shows the corridor as in the reference. Door 61 (axis
  2, 0..90°, speed 2) opens by frob to (−37.88, −1.75) heading 32767
  (90° about the hinge at y −1.75), the player walks through to x
  −71.8; closed again at (−36.13, 0) heading 16385 it stops the player
  coming back at x −37.46 (face −36.255 + 1.2) and from the hall at
  −34.80 (m4_physobj). The host's sim runs faster than real time
  (min_frame_time per frame).
- gamestr: 1.37 releases the tables' properties in the destructor,
  after the property manager's End destroyed every property; the port
  releases them at the aggregate's End (AddressSanitizer: use after
  free at exit, a crash on the host once the heap layout changed).

## Object motion (2026-11-28, critical path step 4.3)

- Which objects simulate: an object model with 1..5 submodels, mass > 0,
  sphere or point type, not the player, a creature, rope, door, moving
  terrain or pressure plate and not location-controlled (PhysControl
  flag) gets a dynamics block and runs through the same pipeline as the
  player (StartFrame, controls, ConstrainAll, dynamics, object
  contacts, terrain and object collisions, resolve, positions).
  PhysicsFrame (inside PhysUpdate 0x0050B6B0, at 0x0050B750) runs the
  doors first, then the awake models, the player last; models woken by
  a push in this frame join before the player.
- Training: of the 63 saved models three can move, the loose spheres
  162 (mass 6, elasticity 7, radius 0.6), 182 (30, 1, 0.37) and 349
  (30, 1, 1.02). All three are saved awake (flags 0x0) a little above
  the floor (162 at 1.07 → rests at 0.61, 182 0.85 → 0.38, 349 1.165 →
  1.02); they drop and sleep within the first second. Nothing moves
  after that by itself.
- Sleep (cPhysModel::SetSleep 0x00517560): a model sleeps once it is
  allowed to (no door, moving terrain or pressure plate contact, no
  contact moving faster than 0.01), at rest (no rest axes, or friction
  and PhysObjOnGround) and its velocity is zero. Waking wakes its
  contacts (WakeUpContacts 0x00509F90). A sleeping model is off the
  awake list and costs nothing per frame.
- Gravity is kGravityAmt (32/s²) times the model's m_gravity (Physics.SetGravity
  0x0052C630). The bounce dampens a sphere's velocity into the wall by
  elasticity · 0.1 (162: 70 %, 182/349: 10 %).
- BounceSphereOBB 0x0050A570: a 2 % elastic exchange along the face
  normal, a location-controlled box counting 200; BounceSpheres
  0x0050A010: half the one-dimensional exchange along the centre line,
  a location-controlled model counting 1000 and standing still.
- Pushes (UpdateObjectContacts, the second half of ConstrainFromObjects
  0x00505BC0): two models in contact and closing along their normal
  (level between spheres unless one is straight above) both take the
  mass-weighted half of their velocities; a pushed model its
  constraints stop constrains the pusher.
- PHYS_SYSTEM's tail: the contact links are a code list (1..4 records,
  5 = done, cPhysContactLinks::Read 0x005033F0), then the subscriptions
  (cSubscribeService::Read 0x004558A0: num_bits, count, per entry obj
  and 14 shorts). re/formats/physsys.md.
- Messages (phmsg.obj): cSubscribeService made with 3 bits (PhysInit,
  push 3 at 0x0052967C); IsSubscribed checks only those 3 bits, so any
  subscribed object also gets PhysFellAsleep/PhysWokeUp (bits 0x08,
  0x10). MadePhysical/MadeNonPhysical go to every object. Collisions go
  to both objects, the second with the normal reversed and the first as
  its collision object. sPhysMsg is 0x78 bytes; its persistence writes
  the sScrMsg and version 3 only. 1.37 passes an uninitialized local as
  the collision's momentum (the port: the kinetic energy into the
  contact).
- Physics service (IID 0x141): Subscribe/UnsubscribeMsg return S_FALSE;
  LaunchProjectile is gunproj's launchProjectile (0x004BF1D0); Set/
  GetVelocity and Set/GetGravity act on the model.
- Properties: PhysAttr (cPhysAttrOps::Read 0x005217D0: 12 fields in
  order, edge_trigger to a bool) and PhysControl (cPhysControlOps::Read
  0x00521880: from version 1000 the type and three vectors; before, a
  flag word in front of each value: 1 axis velocity, 2 velocity, 4 rot
  velocity, 8 and 0x10 two flag-only words) are read; PhysState and
  PhysDims are plain 12-long blocks.
- OSM (miss01.osm): Physics (base of the physics scripts, nine empty
  handlers); CollisionStick subscribes to its collisions on
  BeginScript; CanAttachTo needs CanAttach true, then a Texture always,
  else an Immobile object that is no RotDoor/TransDoor/MovingTerrain,
  with RandFlt0to1·100 ≤ its own scriptTiming (default 100); it replies
  NonPhys (4) when it sticks, Slay (3) otherwise; the stuck arrow lives
  30 s (×5 when the player is CulpableFor it) and goes unless rendered
  that frame. PhysReporter (the archery targets) subscribes to contacts
  and posts PhysContactCreate (and PokeStim on the poke stimulus) to its
  ScriptParams "Coordinator". In the training 7 objects subscribe (5
  PhysReporter, 2 CollisionStick).
- Host timing: the host's sim frames are 10 ms. With them sphere 162
  (elasticity 7) keeps hopping by about 0.01 on the floor (the drop in
  one frame stays above the rest threshold), as 1.37 would at 100 fps;
  with `ppc_frame_ms=34` (the PowerBook's frame) it sleeps.

## Climbing and mantling (2026-11-28, critical path step 4.4)

- Model fields (cPhysModel): climbing object 0xAC, mantle state 0xB0,
  mantle target 0xB4, rope segment 0xC0, rope share 0xC4. Climbing and
  mantling are the player's only (BreakClimb, CheckClimb, CheckMantle,
  BreakMantle return for other models, phclimb.cpp).
- Mantling is against the terrain only: CheckMantle 0x004FE3C0 casts
  with PortalRaycast (no OBBs, no CanMantleOnto check). It needs the
  jump key held (cPlayerMode::IsJumping). Casts: from the head up by
  the ledge height 3.5 (a hit fails), forward by twice the head radius
  along the level facing (a hit fails), down by twice 3.5 (must hit:
  the ledge). The target: where a forward cast from the head, then the
  body, then the foot hits the wall, 0.55 of the forward step back from
  it (else under the body), z = ledge + radius·1.02 − 1.8 + 1.0. Then
  the state is 1, PlayerMotionActivate(kMoDisable), schema "garclimb".
  Mantling (also an older mantle), the move to the target and from
  there one step forward and 3 up must be valid positions
  (PhysObjValidPos 0x0052B310: the model in a cell, spheres
  SphrSphereInWorld, points in a cell; terrain only), else BreakMantle.
- Callers: PhysPlayerJump 0x0052DE00 after the jump (climbing:
  BreakClimb(jumping), else CheckClimb; mantling: BreakMantle, else
  CheckMantle); a terrain face contact (0x00511DE0) when the model had
  no contacts, is not in water and the face's normal z < 0.7071; an
  edge contact (0x00512080) whose normal points down. JumpProc
  (0x00418380) jumps when on the ground, in water or climbing and not
  mantling; letting go of jump while mantling calls BreakMantle.
- UpdateMantling 0x004FEDE0 (after cPhysModel::UpdateModel for each
  moving model in UpdateDynamics 0x0050B810; its timer is the static
  0x007E0D2C): 1: for 0.3 s the target is the head's x/y at the
  model's z; 2: the mantle target, the head's spring 0.6·(1/d² when d²
  ≥ 1); the head there (d² < 0.0001): the model at the head, all five
  offsets 0, target 2.4 ahead along the level facing, head spring
  0.012; 3: for 0.4 s the head's velocity ×10, then target 0.8 up, head
  offset 1.8 again, "garclimbend"; 4: the head's velocity × 30/d²
  clamped to 30..50 until it is there, then the offsets back (body
  −0.6, knee −2.6, shin −2.2, foot −3), a cast down 4 from the target,
  hit + 3.1; 5: BreakMantle. cPhysModel::SetTargetLocation 0x00518360
  sets the target and the end, and runs the submodels' target, spring
  and end as for a 0.1 s frame.
- BreakMantle 0x004FE100: offsets and head spring (0.6) back,
  PhysSetModLocation 0x00529DA0 (model and submodels at their turned
  offsets plus the motion's), kMoEnable, state 0; an invalid position
  is searched back along the facing, then up, 0.1 to 4 in 0.1 steps.
- While climbing or mantling there is no gravity (0x0050D670 adds it
  only with no climbing object and no mantle state 1..4), friction acts
  also under velocity control while mantling, and PhysGetFriction
  0x0052D7D0 adds kFrictionFactor·kGravityAmt (0.96) (plus texture
  climbability, GetObjClimbability). ControlVelocity 0x005137C0 projects
  the control velocity level only when not climbing: climbing, the
  player moves along his facing (looking up: up). PhysAdjustPlayerHead
  0x00530650 does not tilt the head while mantling.
- A collision of a mantling model (ResolveCollision 0x0050EFF0, after
  DetermineCollisionResult) ends the mantle.
- CheckClimb 0x004FDBE0: the first object contact of a submodel with an
  OBB side that is climbable (climbableSides bit) and not facing the
  same way as the player (normal · facing ≤ 0), or with a rope point
  ahead (facing · (point − submodel) > 0; segment = point, clamped to
  1..n). Then ConstrainFromObjects for that submodel, mode Climb (3), the
  climbed object the ground object, the foot's last step. For a rope
  1.37 also adds 5× the head's level velocity to the point's. Callers:
  PhysPlayerJump; the sphere–OBB contact (0x005127C0) and the
  sphere–sphere contact (0x00512480, with a rope) when the model had
  no contacts. A sphere–sphere contact with a rope that is not climbed
  is destroyed again (it bounces only).
- BreakClimb 0x004FD680: jumpThru is IsRopeClimbing (the argument is
  overwritten); an OBB within 1 of its top (along its up axis, half its
  z edge) is jumped through too, else the normal of the side touched.
  Through: normal = 2·facing + 0.1·up, a rope gets 1.0 s pass-through
  (+0x94, CheckModelObjectCollisions 0x00507FB0 skips models with
  pass-through > 0). Jumping: velocity += 5 × (facing mirrored at the
  side, halved, when facing it; else the facing, or the through
  direction). All contacts go, head spring 0.6, no climbing object,
  segment −1, ground object 0, mode Jump or Stand. Callers also: a foot
  face contact (0x00511DE0), CheckStep after a step, ComputeRopeSegPct
  off the rope's bottom, ConstrainFromObjects farther than 2 from the
  box.
- ConstrainFromObjects 0x00505BC0: returns at once for a rope model;
  contacts with the climbed object are neither broken nor constrained;
  then (per submodel call) a rope gives four constraints, ±(seg × x) and
  ±(seg × y) (seg the normalised segment): only along it; an OBB, with
  the body submodel in front of side i (distance > 0): a non-climbable
  side constrains with normal (i+3)%6 (no moving away), one climbable
  side in front gives ±its normal, two (an edge) ± the distance-weighted
  sum of both normals.
- Ropes: UpdateModel 0x00518300 runs UpdateRopeClimbing 0x00518970
  between the model's target and end: the target on the segment
  (point(seg) + (point(seg−1) − point(seg))·share), 1.0 behind along the
  model's facing turned to the segment and 0.1 to its right, plus the
  frame's move, if valid (else the model stays); the model's facing is
  turned to the segment. ComputeRopeSegPct 0x00518610 (in
  UpdatePositions for rope climbers): below the lower point the next
  segment down at share 1, or BreakClimb at the last; above the upper
  point the next up at share 0 (at the top nothing); else the share.
- DeployRope 0x00520350 (from PhysInit and the PhysRope listener):
  PhysRope is {length, deployed, desired length}; a cast down from the
  object's position by desired + 1, a hit gives length = drop − 1. A
  deployed rope's eight points start all at the top (ObjPosGet + gravity
  · 0, as written), its springs then hang them; an undeployed one coils
  randomly. Training: rope 62 (TestRope) at (−41, 178, 17.99), desired
  30, the floor z 0: length 16.99 (as saved); rope 85 at (23, 226,
  13.99), 12.99. Both ropes are creatures too (flags 0x405040), mass 5,
  collision type 1 (bounce), points of radius 0.
- Stepping onto OBBs: ResolveCollision 0x0050EFF0, the player's foot,
  shin or knee against an OBB side with normal z < 0.4 (0x006886F8) of a
  box without climbable sides runs CheckStep 0x00510510 with the box:
  the three casts (up 2, forward the foot's velocity · 0.01, down 4) go
  against that box only (RayOBBCollideCheck 0x0050AAC0: per side d1/d2
  of start and end; both outside misses, the latest entry from outside
  is the side hit, the earliest exit from inside; a hit if entry < 1 and
  entry < exit). The lift is at least 0.3 (+0.02), the spheres are
  checked against the terrain only; then BreakClimb, an object contact
  of the foot with the side hit, the box the ground object, mode stand,
  the box's contacts woken. A climbable box under foot, shin or knee
  does not bounce. The training has no box low enough to walk onto:
  the tables' OBBs are their tops only (343, 16, 55: 2.04..2.54 above
  the floor, under the body sphere), the other small OBBs are wall
  lamps; jumping at a table the foot meets the slab's side and steps
  onto it.
- Training data: no OBB has climbable sides (all 0x0; physlist), so the
  ladder path is untested on mission data. The Mantelling station's
  wall: floor z 11 (cell 57), wall y 197, ledge z 17. The Jumping
  station's pit: course top z 11, gap x −10..−4. The rope hangs under a
  beam (x −42..−40, z 18..20): the climber's head stops at z 18 (model
  z 15.15).
- Host results (m4_climb, ppc_frame_ms=34): mantle 14.00 → 20.00 in
  2.0 s (y 195.79 → 198.07); the pit crossed running (x −16 → 6.5 at z
  14); table 343 stepped onto by 0.32 (model z 5.54); rope grabbed at
  segment 6, climbed to segment 2 share 0.66 (z 15.14), the jump off
  (+10 east, 14.5 up) lands on the course top at x −34.93 after a
  mantle at its wall (the first mantle broken in state 2 by a
  collision, the second, still holding jump, completes).

## Open questions

- Retail OldDark `THIEF.EXE` 1.37: now in `$THIEF_CD_INSTALL_DIR` (2026-11-10); diff against DromEd 1.37 still open. NewDark `THIEF.EXE`: no symbols in the file (only an RSDS pointer to `dark.pdb`), Direct3D 9 with pixel shaders (`cD8Effect_PostProcess`, bloom).
