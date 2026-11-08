# World representation (chunk `WR`, v0.23)

Status 2026-11-07: `tools/wrread.py` reads the chunk of all 17 Thief Gold
missions and ends exactly at the chunk end; `tools/wrview.py` draws it
(m0.4). Sources in DromEd 1.37 (`wrloop.cpp`, `wrbsp.cpp`, `csg.c`):

| Function | Address | Reads |
|---|---|---|
| WR chunk loader (static, no symbol) | 0x0045DA90 | size, then the three below |
| `ReadWR` | 0x0045D4B0 | cells, BSP |
| `ReadWriteNonPtrPortalCell` | 0x0045CFE0 | cell header (31 bytes) |
| `wrBspTreeRead` | 0x0045C3D0 | extra planes, BSP nodes |
| `ReadWriteLight` | 0x0045D820 | light tables |
| `load_csg_internal_database` | 0x00556600 | editor CSG data |

All values little-endian, read field by field. Layout of the chunk data:

```
u32  size              loader reads it when minor >= 0x12 (not the byte size)
u32  num_cells
cell[num_cells]
u32  num_extra_planes; plane[n] (normal 3×f32, d f32)
u32  bsp_size; node[n] (5×u32 as stored, below)
light tables
CSG database (editor only)
```

## Cell

Header, as read by `ReadWriteNonPtrPortalCell` (target offsets of the
in-memory `PortalCell`, 0x54 bytes):

| Read | Size | PortalCell | Field |
|---|---|---|---|
| 1 | 1 | +0x00 | num_vertices |
| 2 | 1 | +0x01 | num_polygons (portals last) |
| 3 | 1 | +0x02 | num_render_polygons (first ones) |
| 4 | 1 | +0x03 | num_portals |
| 5 | 1 | +0x04 | num_planes |
| 6 | 1 | +0x05 | medium (air, water, solid...) |
| 7 | 1 | +0x06 | flags |
| 8 | 4 | +0x1C | open (not the index list size) |
| 9 | 2 | +0x30 | size of the vertex index list |
| 10 | 1 | +0x32 | num_anim_lights |
| 11 | 1 | +0x33 | motion index |
| 12 | 12 | +0x44 | bounding sphere centre |
| 13 | 4 | +0x50 | bounding sphere radius |

Then, in this order:

1. vertices: `num_vertices` × 3 f32 (x, y, z; z is up).
2. polygons: `num_polygons` × 8 bytes: flags, num_vertices, plane,
   clut (u8 each), destination cell (u16, portals), motion index, pad.
   The last `num_portals` polygons are portals; the first
   `num_render_polygons` are drawn (a few, e.g. water surfaces, are both).
3. render polygons: `num_render_polygons` × 0x30:
   `tex_u` (3 f32), `tex_v` (3 f32), `u_base` (u16), `v_base` (u16),
   texture (u8, TXLIST index), origin vertex (u8, index into this
   polygon's vertex list), cache handle (u16, zeroed on load), texture
   scale (f32), centre (3 f32).
4. `u32 n`, then `n` bytes: vertex indices of all polygons in order
   (`num_vertices` of each polygon).
5. planes: `num_planes` × (normal 3 f32, d f32); visible side
   `n·p + d > 0`.
6. animated lights: `num_anim_lights` × u16 (light numbers).
7. lightmap headers: `num_render_polygons` × 0x14: u (s16), v (s16),
   pitch (u16), height (u8), width (u8), data pointer, dynamic pointer
   (u32 each, ignored), animation flags (u32, one bit per entry of the
   cell's animated light list).
8. lightmap data: per render polygon `1 + popcount(flags)` maps of
   `pitch × height` bytes (8-bit intensity, 255 = full); the first is the
   static light, the others belong to the animated lights in bit order and
   are added when the light is on.
9. `u32 n`, then `n` × u16: light indices of the cell.

## Texture and lightmap coordinates

From `draw_surface_texture_only` 0x005508D0 and
`draw_surface_lightmap_only` 0x00551200 (`ptdrawhw.c`). For a point P
on the polygon, O = the polygon's origin vertex, U = tex_u, V = tex_v:

```
a = (P-O)·U   b = (P-O)·V
if U·V == 0:  s = a/|U|²            t = b/|V|²
else:         det = |U|²|V|² - (U·V)²
              s = (a|V|² - b(U·V))/det   t = (b|U|² - a(U·V))/det
s += u_base/4096   t += v_base/4096
texel     = (s·64, t·64)            (scaled by 2^(6-log2 size) for D3D)
lightmap  = (s·4 - u, t·4 - v)      (lightmap texels, header u/v)
```

One lightmap texel covers 16×16 texels of a 64-texel texture.

## BSP

`wrBspTreeRead`: each node is stored as u32, then two s32 (cell, plane
index; cell -1 means an extra plane, both -1 none), u32, u32. In memory the
plane pair becomes a pointer into the cell's planes.

## Light tables (`ReadWriteLight`)

`num_light` (u32), `num_dyn` (u32), 0x300 × 0x28 bytes static lights,
0x20 × 0x28 dynamic lights, `n` (u32), `n` × (cell u16, light u16).
A light record is `mls_multi_light`: location, direction (3 f32 each),
brightness, inner, outer, radius (f32). `n` is up to 8218 (`miss7.mis`).
The game's loader stops here (the port reads it in
`Dark/wrloop.cpp`, in-memory layout in `Dark/wrdb.h`).

## CSG database (editor only)

`load_csg_internal_database`: `num_cells` (u32), per cell one s32 brush
face per render polygon, `num_brushes` (u32), faces per brush
(`num_brushes` × u32), per brush that many 0x20-byte faces, reference
counts (`num_brushes` × u32), per brush that many 8-byte references. The
game does not need it; the port skips it.
