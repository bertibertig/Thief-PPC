# Creature meshes (`.bin` "LGMM", mm library `mms.h`) and saved poses

Status 2026-11-10: read by `retro68/Dark/objmodel.cpp`, posed by
`UnportedCreatures.cpp`, drawn by `rendobj.cpp` (m3.4 in progress). The
files are in `res/mesh.crf` (zip, Deflate) at the root. Their textures
are GIFs in `txt16\` and `txt\` of the same archive.

All values are little-endian and packed.

## Header (68 bytes)

```
+0    char[4]  "LGMM"
+4    u32      version (1 or 2)
+8    float    radius
+12   u32      flags
+16   u32      app data (set at run time)
+20   u8       layout (0 by material, 1 by segment)
+21   u8       segments
+22   u8       materials
+23   u8       material segments
+24   u16      polygons
+26   u16      vertices
+28   u16      weights
+30   u16      pad
+32   u32      offsets: mappings, segments, materials, material
               segments, polygons, polygon normals, vertices, vertex
               uv/normals, weights
```

The polygon normals fill the gap up to the vertices (12 bytes each).

## Records

- **Segment** (20 bytes): +0 bounding box u32, +4 joint u8,
  +5 material segments u8, +6 first mapping u8, +7 flags (1: stretchy),
  +8 data chunk.
- **Data chunk** (12 bytes): polygons, first polygon, vertices, first
  vertex, first weight, pad (u16 each).
- **Material**:
  - Version 1 (40 bytes): +0 name[16], +16 handle, +20 inverse palette
    index (colour) or uv scale, +24 type (0 texture, 1 colour),
    +25 material segments, +26 first mapping, +27 flags, +28 data chunk.
  - Version 2 (56 bytes): name[16], +16 caps (1 alpha, 2
    self-illumination), +20 alpha f32, +24 self-illumination f32,
    +28 unused, then the version 1 fields from +32 (handle).
- **Material segment** (16 bytes): data chunk, +12 material u16,
  +14 segment u16.
- **Polygon** (16 bytes, triangles): 3 vertex u16, +6 material u16,
  +8 plane distance f32, +12 normal index u16, +14 pad.
- **Vertex**: 3 floats in the space of the segment's joint.
- **Vertex uv/normal** (12 bytes): u, v floats, normal packed 10:10:10
  as in the md light entries.
- **Weight**: f32 per vertex of a stretchy segment (0 at the parent
  joint, 1 at the segment's joint).

## Saved creatures (`CRET_SYSTEM` in `.mis`, `CreaturesRead` 0x0053BDF0)

```
s32      version (9 in miss1.mis)
v >= 7:  s32 motion map count, then entries: motion s32, name char[16]
s32      creature count, then per creature:
  s32 obj, s32 type (Dark creature descriptor index: 0 humanoid, 10 rope)
  v >= 3: s32 torsos, s32 limbs, torso[] (268 bytes), limb[] (302 bytes),
          f32 primitive scale
  v >= 4: s32 tracking obj, 3 f32 tracking location, 9 f32 head
          orientation
  v >= 8: f32 physics scale; v >= 9: s32 ballistic style;
  v >= 10: s32 maximum angular velocity
  v >= 6: motor state (44 bytes), s32 buffer size, buffer:
          9 f32 global orientation, s32 joints, u8 joint map[joints],
          quaternions (w, x, y, z f32) per joint and one for the root,
          motion list
```

- **Torso** (268 bytes): joint s32, parent torso s32 (−1 for the
  first), fixed points s32, joint ids s32[16], points 3 f32 [16].
- **Limb** (302 bytes): torso s32, bend s32, segments s32, joint ids
  s16[17], unit vectors 3 f32 [16], lengths f32[16].
