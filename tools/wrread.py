#!/usr/bin/env python3
"""Reads the world representation (chunk `WR`, v0.23) of a Dark Engine
mission file as documented in re/formats/wr.md (DromEd 1.37 `ReadWR`
0x0045D4B0, `ReadWriteNonPtrPortalCell` 0x0045CFE0, `wrBspTreeRead`
0x0045C3D0, `ReadWriteLight` 0x0045D820,
`load_csg_internal_database` 0x00556600).

Usage: tools/wrread.py MISSION.mis   (prints a summary and checks that the
reader ends exactly at the chunk end)

Import `read_wr(path)` for the cells. Reads only the user's own file.
"""
import struct
import sys

from tagfile import read_tagfile


class Reader:
    def __init__(self, data, pos, end):
        self.d, self.p, self.end = data, pos, end

    def take(self, fmt):
        v = struct.unpack_from("<" + fmt, self.d, self.p)
        self.p += struct.calcsize("<" + fmt)
        return v

    def raw(self, n):
        b = self.d[self.p:self.p + n]
        self.p += n
        return b


def popcount(v):
    return bin(v).count("1")


def read_cell(r):
    (num_verts, num_polys, num_render, num_portals, num_planes, medium,
     flags) = r.take("7B")
    (field_1c,) = r.take("I")           # +0x1C, meaning open
    (polymap_size,) = r.take("H")       # +0x30, bytes of the vertex index list
    num_anim_lights, motion_index = r.take("2B")  # +0x32, +0x33
    sphere = r.take("4f")               # +0x44 centre, +0x50 radius
    cell = {"medium": medium, "flags": flags, "field_1c": field_1c,
            "motion_index": motion_index, "sphere": sphere}
    cell["verts"] = [r.take("3f") for _ in range(num_verts)]
    polys = []
    for _ in range(num_polys):
        pflags, nv, plane, clut, dest, motion, _pad = r.take("4BH2B")
        polys.append({"flags": pflags, "num_verts": nv, "plane": plane,
                      "clut": clut, "dest": dest, "motion": motion})
    cell["polys"] = polys
    cell["portal_start"] = num_polys - num_portals
    render = []
    for _ in range(num_render):
        tex_u = r.take("3f")
        tex_v = r.take("3f")
        # +0x18 u/v base in 1/4096 of 64 texels, +0x1C texture (TXLIST index),
        # +0x1D origin vertex (index into the polygon's vertex list)
        u_base, v_base, texture, origin, _cache = r.take("2H2BH")
        tex_mag, = r.take("f")
        centre = r.take("3f")
        render.append({"tex_u": tex_u, "tex_v": tex_v, "u_base": u_base,
                       "v_base": v_base, "texture": texture, "origin": origin, "scale": tex_mag,
                       "centre": centre})
    cell["render"] = render
    (index_count,) = r.take("I")
    if index_count != polymap_size:
        raise ValueError(f"index list {index_count} != header {polymap_size}")
    idx = r.raw(index_count)
    pos = 0
    for p in polys:
        p["indices"] = list(idx[pos:pos + p["num_verts"]])
        pos += p["num_verts"]
    cell["planes"] = [r.take("4f") for _ in range(num_planes)]
    cell["anim_lights"] = list(r.take(f"{num_anim_lights}H")) if num_anim_lights else []
    lm = []
    for _ in range(num_render):
        u, v, pitch, h, w, _data, _dyn, anim = r.take("2hH2BIII")
        lm.append({"u": u, "v": v, "pitch": pitch, "h": h, "w": w, "anim": anim})
    for info in lm:
        n = popcount(info["anim"]) + 1
        size = info["pitch"] * info["h"]
        info["maps"] = [r.raw(size) for _ in range(n)]
    cell["lightmaps"] = lm
    (num_light_indices,) = r.take("I")
    cell["light_indices"] = list(r.take(f"{num_light_indices}H"))
    return cell


def read_wr(path):
    t = read_tagfile(path)
    chunk = next(c for c in t["chunks"] if c["name"] == "WR")
    with open(path, "rb") as f:
        data = f.read()
    start = chunk["offset"] + 24
    r = Reader(data, start, start + chunk["size"])
    (data_size,) = r.take("I")          # read by the chunk loader, not ReadWR
    (num_cells,) = r.take("I")
    cells = [read_cell(r) for _ in range(num_cells)]
    (num_extra,) = r.take("I")
    extra_planes = [r.take("4f") for _ in range(num_extra)]
    (bsp_size,) = r.take("I")
    bsp = [r.take("I2iII") for _ in range(bsp_size)]
    # ReadWriteLight 0x0045D820: static/dynamic light tables (0x28 bytes each)
    num_light, num_dyn = r.take("2I")
    light_raw = r.raw(0x28 * 0x300)
    light_this = r.raw(0x28 * 0x20)
    (num_anim_map,) = r.take("I")
    anim_map = [r.take("2H") for _ in range(num_anim_map)]
    light_end = r.p - start  # where the game's loader stops reading
    # load_csg_internal_database 0x00556600 (csg.c, editor only): per cell one
    # brush face id per rendered polygon, then brushes, faces, references
    (csg_cells,) = r.take("I")
    brfaces = [r.take(f"{len(c['render'])}i") for c in cells[:csg_cells]]
    (num_brushes,) = r.take("I")
    faces_per_brush = r.take(f"{num_brushes}I")
    for n in faces_per_brush:
        r.raw(0x20 * n)
    ref_counts = r.take(f"{num_brushes}I")
    for n in ref_counts:
        r.raw(8 * n)
    return {"version": chunk["version"], "cells": cells, "extra_planes": extra_planes,
            "bsp": bsp, "num_light": num_light, "num_dyn": num_dyn,
            "anim_light_to_cell": anim_map, "csg_brushes": num_brushes,
            "brush_faces": brfaces, "data_size": data_size, "end": r.p, "chunk_end": r.end,
            "light_end": light_end, "size": chunk["size"]}


def main():
    wr = read_wr(sys.argv[1])
    cells = wr["cells"]
    polys = sum(len(c["polys"]) for c in cells)
    render = sum(len(c["render"]) for c in cells)
    portals = sum(len(c["polys"]) - c["portal_start"] for c in cells)
    textures = sorted({rp["texture"] for c in cells for rp in c["render"]})
    lm_bytes = sum(len(m) for c in cells for l in c["lightmaps"] for m in l["maps"])
    xs = [v[i] for c in cells for v in c["verts"] for i in (0,)]
    ys = [v[1] for c in cells for v in c["verts"]]
    zs = [v[2] for c in cells for v in c["verts"]]
    print(f"WR v{wr['version']}: {len(cells)} cells, {polys} polygons "
          f"({render} rendered, {portals} portals), {len(textures)} texture ids, "
          f"lightmaps {lm_bytes} bytes, {len(wr['extra_planes'])} extra planes, "
          f"BSP {len(wr['bsp'])} nodes, {wr['num_light']} static + {wr['num_dyn']} dynamic "
          f"lights, {len(wr['anim_light_to_cell'])} anim light cells, "
          f"{wr['csg_brushes']} CSG brushes")
    print(f"bounds x {min(xs):.1f}..{max(xs):.1f} y {min(ys):.1f}..{max(ys):.1f} "
          f"z {min(zs):.1f}..{max(zs):.1f}")
    print(f"reader end 0x{wr['end']:X}, chunk end 0x{wr['chunk_end']:X}: "
          f"{'exact' if wr['end'] == wr['chunk_end'] else 'MISMATCH'}")


if __name__ == "__main__":
    main()
