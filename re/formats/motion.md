# Motions (`motiondb.bin` and `.mc` capture data)

Status 2026-11-10: read by `retro68/Dark/motdb.cpp`, `motset.cpp`,
`motschem.cpp`, `namemap.cpp` and the tag database files (`tagdb*.cpp`,
`fcytagdb.cpp`). The port plays the humanoids' idle motions (m3.4).

All values are little-endian and packed (no padding).

## `motiondb.bin`

A tag file at the game root (the original falls back to
`resname_base\mschema\`). It holds one block, "MotDBase", version 1.8. In
the German GOG data the block is 236272 bytes long and is read exactly to
its end. The parts follow each other in this order.

### Name map (`cNameMap::Load` 0x00423FF0)

```
s32      highest ID
s32      lowest ID
s32      count (highest − lowest + 1)
count ×  u8 marker: '+' then char[16] name, '-' for an unused ID
```

### Motion set (`cMotionSet::Load` 0x00537620)

1. Name map of the motions (554 in Thief Gold).
2. `u32` count, then per motion an `sMotStuff` record (24 bytes):
   - flags u32
   - blend length u16: milliseconds of the transition into the motion
     (500 by default)
   - end direction u16: the heading change by the motion's end, 65536
     per turn (`BH111210` 20460, about +112°; `BH111211` 45341, about
     −111°)
   - translation, 3 floats: where the butt ends up, in the motion's base
     frame
   - duration float: seconds
3. `u32` count, then per motion (`cMpsMotion::Read` 0x00536960):
   - the `mps_motion` record (112 bytes):
     - type s32 (0 = capture)
     - signature u32
     - frames float
     - frequency s32 (frames per second)
     - motion number s32
     - name char[12]
     - app type u8, app data u8[63]
     - component count s32, a pointer (ignored)
     - flag count s32, a pointer (ignored)
   - the components, 12 bytes each: type s32 (1 translation, 0
     rotation), joint s32, handle u32
   - the flags, 8 bytes each: frame s32, flag u32

### Database (`cMotionDatabase::Load` 0x005357B0)

1. Name map of the motion archetypes (13; index 7 is `StandWith90s`).
2. Name map of the tags (113; `Stand` is token 4).
3. Actor type count, u32 (9).
4. Fancy tag database (`cFancyTagDatabase::Load` 0x00412550):
   - `u32` count, then per tag `sTagInfo`: is-mandatory s32, weight
     float.
   - `u32` category count (one per actor type), then per category a tree
     (`cTagDBDatabase::Load` 0x00456B30, `cBranch::Load` 0x00455A90).
     Each node holds:
     - data count u32, then per entry data s32 and weight float;
     - branch count u32, then per branch the key (12 bytes: type u32,
       then min s32 and max s32, which share their 8 bytes with an enum
       value list) followed by the child node.
5. Schema count u32 (457), then per schema (`cMotionSchema::Load`
   0x005366C0):
   - archetype s32, schema ID s32, flags u32
   - time modifier float, distance modifier float
   - motion count u32, then the motion indices (u32)

### Matching (`cFancyTagDatabase::GetMatches` 0x004128B0)

- The input tags are sorted by type, then by value
  (`MatchPartialSet` 0x004564A0).
- A mandatory tag in the database must be in the input.
- A node's data counts as matched once no required tag is left
  (`MatchPartialSetRecursively` 0x004564F0, `cTagDBKey::Match`
  0x00457190).
- `GetBestMatch` (0x005354B0) takes the first match with the highest
  weight. The result is a schema; `GetMotion` (0x005365C0) picks a motion
  from its list by offset.

## Capture data (`<name>_.mc` in `res/motions.crf`)

```
s32           entry count n
u32[n]        offset of each entry from the file's start
per entry     the channel's value for every frame
```

- Component 0 is the translation of the butt (the root joint, 8 in a
  humanoid) since the motion's start: 3 floats per frame.
- The other components are joint rotations: a quaternion (w, x, y, z
  floats) per frame.
- A component's handle is its entry index.
- `mp_evaluate_motion` (0x00614E90) takes frame `floor(f + 0.5)`. The
  frame advances by frequency × dt / 1000; the motion is over at
  `frames − 0.5` (`mp_update_list` 0x00614500).
- Each motion has a base position and heading: the multiped's position
  and the heading of its root orientation when the motion starts
  (`mp_setup_motion` 0x00613C50, `mp_get_heading` 0x00615D30).
- The butt's position is the base position plus the translation turned
  by the base heading (`mp_get_motion_data` 0x00614AD0).
- The root orientation is the base heading turned by the end direction
  in proportion to `frame / frames` (`MotRootRotCallback` 0x00538390).
  The capture data's butt rotation already holds that turn, so it is
  multiplied by the turn's inverse (E398 hack in `MotCompRotCallback`
  0x00538110, enabled by `HackMpUpdate`).
- A new motion blends in over its blend length from the old one held at
  its last frame (`mp_start_motion` 0x006139D0,
  `mp_evaluate_transition` 0x00615180, `mp_blend_motions` 0x00615290).
  Every rotation, the root's included, is slerped and the position
  interpolated by the ramp `(1 − cos(π i / 255)) / 2`, with
  `i = ⌊time / duration × 255⌋`. The first motion blends from the saved
  pose (`mp_setup_current_pose` 0x00613E60).
