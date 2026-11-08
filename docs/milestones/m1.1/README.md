# m1.1 — ThiefPPC starts on the PowerBook: MAIN.PCX and Garrett's voice (2026-11-07)

![MAIN.PCX on the PowerBook](powerbook-main-pcx.png)

The main menu's background `MAIN.PCX` (640x480, 8-bit with its own
palette), read from the German GOG `res/intrface.crf` by the
reconstructed resource code and shown on the PowerBook through the
port's DirectDraw. The picture is the DirectDraw primary surface saved by
the autotest's `shot` on the Mac (RGB555). The menu's buttons are
separate PCX files (`MAINA_*`, `MAINB_*`, `MAINC_*`) that the front
end (Phase 2) draws on top.

(Correction 2026-11-08: `garstrn1.wav` turned out to be a strain noise,
not speech; m1.2 plays the spoken `GAR003.WAV` instead.)

At the same time Garrett's first training line
`Garrett/German/garstrn1.wav` (IMA ADPCM, mono, 22,050 Hz, 62,037
samples) is read from `res/snd.crf`, decoded by the reconstructed
`IMAADPCM` decoder and played through DirectSound on the Sound Manager.

Reconstructed for this milestone (one file per original source file,
`re/symbols/functions.csv` status `reconstructed`, 67 functions):
namedres `filestrm`, `zipstrm` (zlib inflate), `storezip` (central
directory, folders as substorages), `pathutil`, `pcx`; sndsrc
`imaadpcm`; lg `lgassert`, `lglog`; dev2d `gr_init_bitmap`. The
engine's startup (appcore, the aggregates of `CoreEngineCreateObjects`,
resource manager, display device) is not reconstructed yet: a stand-in
WinMain (`retro68/Dark/Unported.cpp`) calls the resource code directly.

Machine: PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2, LaunchAPPL; build
`retro68/build-german-debug` (debug log on) from commit 815515c plus this
milestone's changes; run with

```sh
python3 tools/machw.py autotest tests/autotest/m1_1.txt --out .hw-out/m1_1
```

Verified:

- PowerBook: autotest `result=pass`; log `MAIN.PCX 640x480 type 2 row
  640`; speech buffer at byte 67,693 of 124,074 after 1.5 s with status
  playing (the Sound Manager plays at the expected rate). Heard by ear:
  not checked in this session.
- Host (Linux, same sources compiled natively): MAIN.PCX pixels with
  palette and the decoded speech samples are byte-identical to ffmpeg's
  decoding of the same files.

Measured (debug build, not tuned): opening `snd.crf` (4543 entries)
and reading its directory takes about 4.2 s on the PowerBook; MAIN.PCX
loads in about 0.3 s.
