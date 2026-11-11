# m3.10 — The game on its real object database (2026-11-11)

![The PowerBook before and after the switch, at six m3.3 test positions](powerbook-before-after.png)

Left: the build of critical path step 1.8 (`0cc9fda`), where the old
tag file reader (`UnportedObjects.cpp`) still finds the objects. Right:
the build of step 1.9, where the game loads the mission into the
reconstructed object system, property and link managers, and reads the
objects back from them. Both are the debug build of the software
renderer on the PowerBook G3 Lombard (Mac OS 9.2.2), running
`tests/autotest/m3_3.txt` in the training mission.

## For players: what changed?

Nothing you can see yet, and that was the goal.

Thief keeps everything in a mission in one big database:

- every torch, door, guard and arrow is an object;
- every fact about an object is a property: where it stands, which
  3D model it uses, how bright it glows, whether it is locked, and
  which script runs on it;
- objects are joined by links: what is inside a chest, who patrols
  where, where the player starts.

Objects also inherit most of their properties from templates
("archetypes"). For example, a guard gets his hit points from the
"guard" archetype.

Until now the port only peeked into the mission file for the handful
of values the renderer needed. Now it loads the whole database the way
the 1999 engine does:

- all 245 kinds of property and 57 kinds of link in Thief Gold's
  files;
- inheritance through the archetypes;
- the difficulty level you choose in the menu: on Normal, objects meant
  only for Hard or Expert are removed, as in the original.

The pictures stay the same because the same objects are drawn in the
same places. Under the hood, though, everything that comes next stands
on this database: AI, doors, keys, loot, scripts, saving and loading.
That is why it had to come first.

One small fix comes with it: fire crystals and a few other objects in
later missions no longer get an extra glow that the original game
never gives them. The old reader had wrongly copied it from their
template.

The price for now is load time. Building the database takes about 6
seconds on the 333 MHz PowerBook, where the shortcut took half a
second. Making that faster is on the list.

## What was built (critical path steps 1.1–1.9)

| Step | Content |
|---|---|
| 1.1–1.2 | COM tools, hash tables, the loop manager and dispatcher (`darkloop`, `dispatch.cpp`) |
| 1.3 | Object system core (`objsys`, `objquery`, `objremap`) |
| 1.4 | Property system (`dataops`, `propstor`, `property`, `propman`, ...: 235 functions) |
| 1.5 | Link system (`relation`, `linkman`, `linkstor`, query databases: 228 functions) |
| 1.6 | Traits and inheritance (`traitman`, donor cache: 156 functions) |
| 1.7 | `dbfile`, file variables, quest data, `DarkPrepLevelForDifficulty` (97 functions) |
| 1.8 | Registration of every property and relation in `dark.gam`/`miss*.mis` with its 1.37 descriptor, store and block version (`UnportedProps.cpp`) |
| 1.9 | The game creates the database at startup in 1.37's order, the object system's loop client (`objloop.cpp`), the mission loaded through `dbLoadTagFile` with the difficulty, and the renderer, animated lights, creatures and player start read the properties (`UnportedObjProps.cpp`); `UnportedObjects.cpp` removed |

Details: docs/findings.md "Database load", "Property and relation
registration" and "The game on the real database".

## Verified

- **PowerBook**, both builds `m3_3.txt` with `result=pass`; the log is
  `powerbook-m3_10.log`.
  - Same objects: 89 drawn objects of 233 positioned ones, 9 animated
    lights, 6 creatures posed, player start object 5.
  - Of the ten shots, five are pixel for pixel the same as the old
    build. The other five differ in 1–419 pixels, all in things that
    move with time: the guard's idle motion and the flowing water.
  - Frame times are unchanged: 42/49/43 ms on the three camera turns
    (old build 42/49/43 ms).
  - Load times: database 6084 ms (`dark.gam` about 4.8 s, the mission
    about 1.1 s). The old reader needed 662 ms in the same run.
- **Host** (`tests/host/props_test.cpp`, ASan, all 17 missions):
  - 424,042 property values, 156,822 links and 150,502 link data
    records equal the files' bytes;
  - the renderer's object list matches the old reader in every mission.
- **Host game** with missions 2, 4 and 15 at Normal: 5, 11 and 13
  fewer objects are drawn. `DiffDestroy` removes 7, 12 and 22 there, as
  in the original.
- **Not run**: QEMU and DingusPPC (no change to the platform layer),
  RAVE (m4). The reference comparison of m3.3 still holds, since the
  frames did not change.

Open (docs/todo.md): the database load time (Polish), the 77 property
layouts that are still partial (with their modules in Phase 5), and the
game loop (critical path step 2).
