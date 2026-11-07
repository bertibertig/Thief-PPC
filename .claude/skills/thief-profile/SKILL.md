---
name: thief-profile
description: Measure and analyze Thief PPC performance on the real PowerBook G3 (frame time per zone, memory, per-frame copies) with the in-app profiler and THIEFPROF.csv, for both the software portal renderer and RAVE. Use for every performance claim, before and after optimizations, and when a scene is too slow.
---

# Profiling Thief PPC on Mac OS 9

## Rules

- Numbers only count when measured on the PowerBook G3 Lombard (333 MHz,
  Rage LT Pro, Mac OS 9.2.2) through `mac-hw-test`; never from emulators.
- Compare like with like: same build type, same `options.cfg`, same
  scene and camera path, same renderer. Name the renderer in every number.
- Keep a baseline CSV per scene (git-ignored, `retro68/perf-baselines/`).
- Scenes: the training mission start first (docs/plan.md "Visible
  results"), then the walk scripted for m3/m5.

## Profiler (from Siedler4-PPC, Phase 1)

- `retro68/Platform/thief_prof.c/.h` (Siedler's `s4_prof.c`, renamed):
  compiled in with `-DTHIEF_PROFILE=ON` (`retro68/build-profile`), writes
  `THIEFPROF.csv` beside the app; machw.py fetches it.
- Zones planned for Thief (inclusive): `frame`, `sim` (physics, AI,
  scripts), `portal` (cell traversal, `portal_render_scene`), `surface`
  (lightmapped surface cache, `get_cached_surface` / `pt_surfbuild_*`),
  `tmap` (texture mappers), `objects` (`md` mesh renderer), `rave`
  (lgd3d → RAVE submit), `sound`, `blit` (back buffer to screen), `idle`.
- Markers at mission load and screen changes; `FreeMem()` sampled every
  30 frames.
- Count per-frame copies of the frame buffer: the goal is one blit (or a
  RAVE swap) per frame.

## Budgets

- Software 640x480 on the G3 333 should approach the original's minimum
  spec (P166 at 640x480 software).
- RAVE: per-frame state changes and texture uploads counted separately
  (palettized textures stay CL8 on the card; lightmaps as a second pass).

## Status (2026-11-07)

Nothing to profile yet; profiler arrives with the platform layer.
