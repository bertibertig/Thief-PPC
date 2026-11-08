# m1.2 — 8-bit display, lgalloc, Phase 1 closed (2026-11-08)

![MAIN.PCX in the 8-bit display mode on the PowerBook](powerbook-main-8bit.png)

The stand-in WinMain now uses the game's own display path: it sets
640x480x**8**, attaches a palette made from MAIN.PCX's colours to the
primary surface, writes the picture's palette indices into an 8-bit
offscreen surface and `BltFast`s it to the primary. When presented, the
port turns the 8-bit primary into the Mac's 16-bit window buffer through
the palette, only in the changed areas. After 6 s the palette is set to
half brightness with `SetEntries` on the shown palette, and after 9 s it
is set back:

![The same picture at 50 % palette brightness](powerbook-main-dimmed.png)

Correction (2026-11-08, after listening on the PowerBook): the sample of
m1.1 and of the first m1.2 build, `Garrett/German/garstrn1.wav`, is a
strain noise ("strn"), not speech. The stand-in now plays
`Garrett/German/GAR003.WAV` (5.8 s), Garrett at a locked door: *"Die ist
abgeschlossen. Vielleicht bekomme ich sie mit dem Dietrich auf. Bestimmt
aber mit dem passenden Schlüssel."* The text comes from a local
faster-whisper transcription of ffmpeg's decoding, and the port's decoder
gives the same 127,125 samples as ffmpeg (`tests/host/imaadpcm_test.cpp`).
On the PowerBook it plays at byte 68,399 after 1.5 s, which is the right
rate.

New since m1.1:

- **lgalloc** reconstructed (`membase`, `stdalloc`, `heap`, `poolimp`,
  `multpool`, `primallc`, `memcore`; 70 functions). As in the original,
  every `malloc`/`new` goes through it (`Dark/main.cpp`), replacing
  Retro68's one `NewPtr` per block.
- **namedres `filestrm`**: its own 16 KB read cache.
- Together these bring opening `snd.crf` (4543 entries) from 4.2 s down
  to about 0.2 s on the PowerBook.
- **DirectDraw**: 8-bit palettized surfaces and display mode.
- **Tools**:
  - sdl2macos9 is now a submodule.
  - `tools/host_run.sh` builds and runs the port as a Linux program.
  - `tools/os9-emu.sh` runs the build in QEMU/DingusPPC.
  - `tools/compare_screens.py` compares screenshots; `tools/hfs_name.py`
    computes HFS names for long file names.

Machine: PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2, LaunchAPPL; build
`retro68/build-german-debug`; run with

```sh
python3 tools/machw.py autotest tests/autotest/m1_2.txt --out .hw-out/m1_2
EMU_AUTOTEST=tests/autotest/m1_2.txt tools/os9-emu.sh all
```

Verified:

- **PowerBook:**
  - Autotest `result=pass` with three shots.
  - The 8-bit picture is pixel-identical to m1.1's 16-bit conversion.
  - The picture after restoring the palette is identical to the first one.
  - Directory reads: `intrface.crf` 18 ms, `snd.crf` 201 ms.
  - Speech status was "playing" at byte 68,487 after 1.5 s; not checked by ear.
- **QEMU** (mac99, Mac OS 9.2.2): autotest `result=pass`; all three shots
  are identical to the PowerBook's.
- **Host** (`tools/host_run.sh`): the picture matches at 5 bits per
  channel. The host uses RGB565, so green differs by at most 4.
- **lgalloc**: host stress test `tests/host/lgalloc_test.cpp` passes
  (400,000 random operations, block contents checked, the byte count
  returns to 0).

Phase 1 ends here, with its exit criterion met by m1.1/m1.2. The
startup's tech libraries (appcore, config, res, the rest of namedres,
dispdev, dev2d/g2) moved to Phase 2, which needs them for the main menu
(owner's decision 2026-11-08).
