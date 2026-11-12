# m4.3 — Switching between software and RAVE while playing (2026-11-12)

![Software, RAVE, software, RAVE by the key, on the PowerBook](powerbook-switch.png)

The training mission's start room on the PowerBook G3
(`tests/autotest/m4_3.txt`), each picture after one switch. Top left:
software. Top right: RAVE after `renderer hardware`. Bottom left: back to
software. Bottom right: RAVE again, this time from Ctrl+Option+R. The
free camera rises a little on that last one, because it reads R on its
own (todo, Polish).

This is the owner's request and only in the port. 1.37 picks the renderer
from `game_hardware` when the game mode starts. In the port, the command
`ppc_renderer [toggle|software|hardware]` asks for a switch, and it
happens between two frames: `portal_lgd3d_init` or `portal_lgd3d_term`.
The command is bound to `r+alt+ctrl` in the game's context. The
autotest runs it as `renderer`. Without a usable RAVE engine, the
software renderer stays.

Measured on the PowerBook (debug build, one camera turn in 60 frames,
640x480): 43 ms per frame in software, 33 ms in RAVE.

- Machine: PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2, Rage LT Pro 8 MB.
- Build: `retro68/build-german-debug`, working tree on top of 87e95c0.
- Log: [powerbook-m4_3.log](powerbook-m4_3.log).
