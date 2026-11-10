# m3.6 — The player's moves on the PowerBook (2026-11-10)

![thiefref (software) and the port on the PowerBook in the start room's corner: standing, crouched, leaning left](thiefref-vs-powerbook.png)

Left: the original (OldDark 1.37 under Proton, software renderer).
Right: the port on the PowerBook (software renderer). The port has no
HUD yet.

1. Standing in the corner of the start room (13.45 −5.81, heading
   208.1; `start_corner` in `tests/locations/miss1.txt`).
2. Crouched (C toggles).
3. Leaning left (Q held): the head moves out along the wall and tilts.

| | crouched eye | leaning left (eye, pitch, bank) | jump eye peak |
|---|---|---|---|
| thiefref | 3.60 | 15.11 −7.02, −1.6°, −3.3° | ≥ 7.84 (sampled) |
| port, PowerBook | 3.59 | 15.16 −7.04, −1.7°, −3.4° | ≥ 7.72 (sampled every 150 ms) |
| port, host | 3.58 | 15.13 −7.03, −1.6°, −3.4° | 8.00 |

What was added (docs/findings.md "Player motions, jump, crouch and
lean"):

- **Sim time** (`Dark/simtime.cpp`): frames clamped to 10..125 ms as in
  1.37; the motions, physics and creatures run on it.
- **Player motions** (`Dark/phmodata.c`, `Dark/phmotion.cpp`): the 1.37
  table of 17 head/foot/body offsets, eased in over their duration,
  held motions falling back to rest.
- **Head bob and landing** (`Dark/plyrmov.cpp`): stride motions on
  alternating feet every 2.5–4 units, rest when stopping, the landing dip
  after a fall.
- **Head tilt** (`Dark/phmoapi.cpp` `PhysAdjustPlayerHead`): bank and
  pitch from the neck between body and head.
- **Binds** (`Dark/gen_bind.cpp`): jump, crouch and the three leans as in
  1.37; `PhysPlayerJump` with the 1.37 scale 1.4.

Verified:

- **PowerBook**: `tests/autotest/m3_6.txt` passes (crouch, uncrouch,
  lean left held while the shot is taken, jump, walking backwards);
  values in the table.
- **Host build**: the same script with `ppc_frame_ms=30`; walking with
  head bob: eye 5.32–5.42, bank ±0.1° (reference 5.32–5.38, ±0.1°).
- **Against thiefref**: started with `THIEFREF_AT=start_corner`, driven
  with `key c` and the new `keydown`/`keyup` (also in the autotest
  runners).
- **Not run**: QEMU (smoke test of m3.5 only), DingusPPC (too little
  RAM), RAVE (m4).

Differences (docs/todo.md):

- Climbing (ladders, rope arrows: objects in the physics) and swimming
  (the 5 water cells of the training mission) are not in yet.
- Footstep and landing sounds are not in yet.
- With longer frames the head lags further on its spring while walking
  (pitch −0.5° at 40 ms frames against −0.1° in the reference).
