---
name: os9-emu
description: Run a Thief PPC build headlessly in a Mac OS 8.6/9 emulator (QEMU mac99 with 9.2.2, DingusPPC Power Mac 7600 with 8.6) - deploy into Startup Items of a private OS image copy, boot, collect ThiefPPC-Debug.log and screenshots. Use for software-renderer smoke tests when the PowerBook is off and DingusPPC 8.6 before releases; never for RAVE, performance numbers or final acceptance.
---

# Mac OS 9 emulator smoke tests

`tools/os9-emu.sh [prepare|deploy|run|collect|all|reset|install|gui]`
— copied from Siedler4-PPC together with the platform layer (Phase 1);
until then the commands below describe the Siedler script it is adapted
from.

- The OS base images are shared read-only with the other ports
  (`EMU_WORK_DIR` in `local.env`); this port's working copies, stamps and
  sockets live in `EMU_RUN_DIR` (its own folder, e.g.
  `$EMU_WORK_DIR/thief`), so ports never touch each other's runs.
- `prepare` copies the base image once to `$EMU_RUN_DIR/<engine>-work.img`;
  the base image is never modified.
- `deploy` puts `ThiefPPC` (from `ThiefPPC.bin`), `options.cfg` and the
  game data the build needs into the boot volume's Startup Items (hfsutils;
  emulator stopped). Thief's data is large (`snd.crf` alone 181 MB): deploy
  only the `.crf` archives and missions a test needs, check free space.
- `run` boots headless; `collect` copies `ThiefPPC-Debug.log` and the
  screenshots out; `all` does prepare → deploy → run → collect.

## Rules

- Emulators always run the **software** renderer (no RAVE hardware).
- Real hardware first (`mac-hw-test`); QEMU 9.2.2 only when no real Mac is
  reachable, and say so in the report. DingusPPC (8.6 on the 7600) is
  slow and required before every release.
- An emulator pass is a smoke test only; acceptance and all performance
  numbers come from the PowerBook (`mac-hw-test`, `thief-profile`).
- `run` stops QEMU hard, so the next boot runs a silent disk check: allow
  extra time.

## Status (2026-11-07)

No Thief build yet; script not copied yet (docs/todo.md).
