# Object models (`.bin` "LGMD", md library `mds.h`)

Status 2026-11-08: read by `retro68/Dark/objmodel.cpp`, drawn by
`rendobj.cpp` (m3.3). The files are in `res/obj.crf` (zip, Deflate) at
the root. Their textures are GIFs in `txt16\` (tried first) and `txt\`.
AI and creature models are a different format ("LGMM" in `mesh.crf`)
and are not covered here.

All values are little-endian and packed (no padding).

## Header (110 bytes in version 3, 122 in version 4)

```
+0    char[4]  "LGMD"
+4    u32      version (3 or 4)
+8    char[8]  name
+16   float    radius
...            bounding box and centre (not used by the port)
+60   u16      polygons
+62   u16      points
+64   u16      parameters
+66   u8       materials
+67   u8       vcalls
+68   u8       vhots
+69   u8       subobjects
+70   u32[10]  offsets: subobjects, materials, uvs, vhots, points,
               lights, normals, polygons, nodes, model size
v4:
+110  u32      material flags
+114  u32      auxiliary material offset
+118  u32      auxiliary material entry size (8)
```

Counts that are not in the header come from the gaps between the
offsets: uvs (8 bytes each), lights (8) and normals (12).

## Records

- **Subobject** (93 bytes):
  - +0: name[8]
  - +8: type (0 none, 1 rotating joint, 2 sliding joint)
  - +9: parameter s32
  - +21: matrix, 9 floats as columns
  - +57: offset vector
  - +69: child s16; +71: next s16
  - +77..+88: u16 start/count pairs for points, lights and normals
- **Material** (26 bytes):
  - +0: name[16], the texture file for texture materials
  - +16: type (0 texture, 1 colour)
  - +17: slot (`num`), the number polygons use to name the material
  - +22: colour as RGB 5:5:5 (index into the inverse palette)
- **Auxiliary material** (version 4, 8 bytes): `trans`, `illum` floats.
- **uv**: two floats. 1.0 spans the texture.
- **Point**: 3 floats. **Normal**: 3 floats.
- **Light** (a vertex normal):
  - material u16, point u16
  - normal packed 10:10:10, top bits first, each a 1:1:8 fixed-point
    value
- **Polygon** (12 bytes, then indices):
  - +0: index u16; +2: data u16 (texture slot, palette index or colour
    slot)
  - +4: type: bits 0–2 primitive (1 solid, 3 texture mapped),
    0x18 lit, 0x20 palette colour, 0x40 vertex colour
  - +5: vertex count n; +6: normal index u16; +8: plane distance float
  - Then n vertex indices, n light indices and, for texture-mapped
    polygons, n uv indices (all u16).
  - Version 4 adds one byte: the material index.
  - Nodes name a polygon by its byte offset from the polygon list's
    start.

## Nodes (BSP, drawn back to front by `render_node_b2f` 0x006160E0)

Every node starts with a type byte.

| Type | Layout |
|---|---|
| 4 subobject | +1 subobject index u16, next node at +3 |
| 0 raw | +0x11 polygon count u16, polygon offsets from +0x13 |
| 1 split | +0x11 count before, +0x13 normal u16, +0x15 plane distance float, +0x19 behind node, +0x1b front node, +0x1d count after, polygons from +0x1f |
| 2 call | +0x11 count before, +0x13 node, +0x15 count after, polygons from +0x17 |
| 3 vcall | 0x13 bytes |

Split nodes: if the camera's side + d < 0, the front node is drawn
first, then the behind node. Polygons are back-face culled the same
way: drawn only when the camera's side + d > 0.
