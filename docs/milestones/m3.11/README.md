# m3.11 — The player through the input binder (2026-11-12)

![The start room on the PowerBook: standing, then crouched by the binding](powerbook-start-crouch.png)

The port's training mission on the PowerBook G3 in the software renderer
(`tests/autotest/m3_11.txt`). Left: the start. Right: after `c`
(`crouch`, from `user.bnd`). The keys and the mouse now go through the
reconstructed input binder, the way 1.37 handles them, and no longer
through the stand-in's own key table.

What was added (critical path step 2.1):

- `Tech/inputbnd`: `cInputBinder`, `cIBInputMapper` and
  `cIBVariableManager`, the `.bnd` loader, contexts, aliases, `+`/`-`
  commands and channels that add up (forward, turn, sidestep).
- `Tech/input`: the German keyboard table (`kbasctab`, `kbcntry`).
- `Dark/command.c`: the command system. `Dark/gen_bind.cpp` and
  `Dark/drk_bind.cpp`: the player's variables and their procs (weapon
  and inventory procs log only, for now).
- `Dark/headmove.c`: mouse look (`mturn`/`mlook`), the keyboard turn's
  acceleration, and `headmoveRelax`, which levels the view after
  `lookcenter`.
- `Dark/UnportedInput.cpp`: stand-ins for the ui library's handlers,
  kbsys, mousesys and the head's rotation in the physics.

Checked on the PowerBook (camera `where` after each step): W walks
6.8 units in 0.5 s. Right turns 68° in 0.5 s, speeding up. PageUp looks
up 30° in 0.3 s and `v` levels the view again. Moving the pointer turns
and tilts the head. `c` crouches (eye 5.61 → 3.59; thiefref 5.60 → 3.58)
and stands up again. Shift creeps. The end states match thiefref. Its
`hold` is too unsteady under Proton to compare rates (findings "Input
binder and head control").

- Machine: PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2.
- Build: `retro68/build-german-debug`, working tree on top of 87e95c0.
- The Mac's game root needs `default.bnd` and `user.bnd` (uploaded
  2026-11-12).
- Log: [powerbook-m3_11.log](powerbook-m3_11.log).
