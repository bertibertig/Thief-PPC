---
name: thief-build
description: Configure and build the Thief PPC Retro68 targets (game, RAVE probe and other test apps; debug/release/profile) and locate the deployable .bin and bundle. Use before any hardware or emulator test, after every code change, and when switching toolchains.
---

# Building Thief PPC

Paths relative to the repo root; machine-specific paths in the git-ignored
`local.env` (template `local.env.example`), loaded with
`. tools/local-env.sh`.

## Toolchain

Retro68 `powerpc-apple-macos` from `RETRO68_TOOLCHAIN` (same build as
Siedler4-PPC); toolchain file
`$RETRO68_TOOLCHAIN/powerpc-apple-macos/cmake/retroppc.toolchain.cmake`.
A build dir is bound to its toolchain. The original is MSVC C and C++;
the reconstructed OSM script modules are linked statically into the game
(docs/plan.md, Phase 5).

## Targets

| Dir | What |
|---|---|
| `retro68/build-raveprobe` | `retro68/RaveProbe` → `ThiefRaveProbe.bin` (m0.3) |
| `retro68/build-german-debug` | the game, German, debug log on (Phase 1+) |
| `retro68/build-german-release` | release build |
| `retro68/build-profile` | German + profiler (`thief-profile`) |

```sh
. tools/local-env.sh
TC=$RETRO68_TOOLCHAIN/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
cmake -S retro68/RaveProbe -B retro68/build-raveprobe -G Ninja -DCMAKE_TOOLCHAIN_FILE=$TC
cmake --build retro68/build-raveprobe
```

RAVE is linked weakly through an import library built in the CMake file
(as in Siedler), so the app also starts without 3D acceleration and falls
back to software.

## Outputs

- `*.bin`: MacBinary for LaunchAPPL (`tools/machw.py run`).
- `.dsk`: HFS image for emulators (Phase 1).
- `ThiefPPC Bundle/`: app + game data tree, built from local data; never
  committed.

## Checks after a build

- No new warnings in touched files; the `.bin` is newer than the sources.
- Never commit build dirs, game data, logs or emulator images (the
  pre-commit hook refuses game data and files over 2 MB).
