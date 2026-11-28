# Physics models (tag block `PHYS_SYSTEM`, v0.1)

Status 2026-11-28: read by the port (`retro68/Dark/phprop.cpp`,
`physapi.cpp` PhysRead, `phmods.cpp`, `phmod.cpp`, `phmodsph.cpp`,
`phmodobb.cpp`); not written yet. Facts from DromEd 1.37 (`PhysRead`
0x00529BC0, `cPhysModels::Read` 0x0051AE10, `cPhysModel::cPhysModel`
0x00514DA0, `cPhysSphereModel::cPhysSphereModel` 0x0051C5A0,
`cPhysOBBModel::cPhysOBBModel` 0x0051A6F0, `cPhysTypeOps::Read`
0x00521730) and checked against `miss1.mis`.

The block is read from the load notification of the `PhysType`
property (`cPhysTypeProperty::Notify` 0x00521BA0) when concrete objects
(partition bit 0x100) are loaded, written on their save. The tag version
must be 0.1 exactly. All values little-endian; 1.37 reads whole
structures through a `read(buffer, size, count)` callback, the port
picks the fields it needs and swaps them.

```
s32 version                   (29 in miss1.mis; 1.37 refuses < 5, the
                               port < 12)
list[3]: moving, stationary, inactive
    s32 count
    model[count]:
        s32 type              (0 sphere, 1 BSP, 2 point, 3 OBB, 4 sphere
                               hat: the class that follows; 1.37 never
                               saves BSP models in Thief)
        cPhysModel            (below)
        sphere / point / hat: f32 radius[num_submodels]
        OBB:                  f32 offset[3]       (version >= 24)
                              f32 edge_len[3]
                              s32 edge_trigger    (>= 16)
                              s32 climbable_sides (>= 20, bit per face)
s32 deferred_count            (>= 23) and 20 bytes each
contact links                 (>= 27; cPhysContactLinks::Read 0x005033F0):
                              a list of records, each opened by s32 code
                              1..4 (the kind of contact link), ended by
                              code 5 (kDoneContactCode); the training's
                              mission saves none (5 at once)
subscriptions                 (>= 17; cSubscribeService::Read 0x004558A0)
    s32 num_bits              (PhysInit makes the service with 3,
                               Dromed.exe 0x0052967C)
    s32 count
    entry[count]: s32 obj, s16 bit_count[14]
```

`cPhysModel` (version 29; the fields' first version in brackets):

```
s32 obj                       (remapped on load)
s32 num_submodels             (OBB 6, one per face; ropes 8 points)
u32 flags                     (kPMF_: 0x200 non-moveable, 0x800 player,
                               0x1000 creature, 0x4000 rope, 0x8000
                               pressure plate, 0x40000 faces velocity,
                               0x100000 moving terrain, 0x200000 door,
                               0x400000 AI collides; door and moving
                               terrain are set again from P$RotDoor,
                               P$TransDoor, P$MovingTer)
f32 gravity                   (6)
s32 type[num_submodels]
f32 base_friction
s32 medium                    (8)
f32 spring_tension, spring_damping per submodel  (11)
s32 point_vs_terrain          (13)
s32 pass_thru_time            (22)
s32 num_attachments, attached (14)
s32 rot_axes, rest_axes       (15)
s32 climbing_obj              (18)
s32 rope_segment, f32 rope_pct (21)
s32 mantle_state, f32 mantle_target[3] (19)
s32 last_squish_time          (25)
position[num_submodels], position  (9; before: 52 bytes each)
    72 bytes: Position location, end, target (22 bytes each: f32 x y z,
    s16 cell, s16 hint, s16 bank pitch heading), 2 bytes padding, a
    pointer
f32 cog_offset[3]
f32 offset[num_submodels][3]  (10)
pressure plate (29, flag 0x8000): s32 state; states 2 and 3 add f32[3]
s32 dynamics flag             1: one cPhysDynData (116 bytes); 2: one
                               plus s32 count (28) and that many more
s32 controls flag             1: one cPhysCtrlData (76 bytes); 2: one
                               plus s32 count (28) and that many more
```

`cPhysDynData`: velocity f32[3] at +0x1C, mass +0x5C, elasticity +0x60,
density +0x64. `cPhysCtrlData`: type at +8 (kPCT_: 1 velocity, 2
rotational velocity, 4 location, 8 rotation).

A sphere model with two submodels whose second radius is −1 is a
sphere hat; a radius below 0.0001 makes a point.

`PhysType` property (`cPhysTypeOps`, block version 1001, 12 bytes):
s32 type, s32 num_submodels, s32 remove_on_sleep (read as a boolean).
Before 1001 a 4-byte word follows the count (dropped); before 1000
remove_on_sleep is missing and the count follows from the type (0 → 6,
2 → 2).

`miss1.mis`: 63 models, all on the moving list (the stationary and
inactive lists are empty), no deferred velocities, the rest of the
block 12 bytes. 54 OBBs (doors flags 0x600000 or 0x200000, crates and
furniture 0 or 0x400000; all with controls 0xC, location and rotation),
4 creatures (two spheres, radii 1.0 and 1.2, flags 0x401000, controls 4),
3 single spheres without controls (objects 162, 182, 349), 2 ropes
(eight points, flags 0x405000). The cross room's door, object 61: OBB at
(−36.13, 0, 2), heading 90°, edges 3.5 × 0.25 × 4.
