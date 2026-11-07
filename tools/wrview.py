#!/usr/bin/env python3
"""Draws a mission's world rep (WR chunk, re/formats/wr.md) on the host:
textured, lightmapped polygons from the player's start point, plus a
top-down plan. Format check for m0.4, not the port's renderer.

Usage: tools/wrview.py MISSION.mis OUT.png [--plan PLAN.png]
       [--pos X Y Z] [--heading DEG] [--pitch DEG] [--eye H] [--fov DEG]

Textures come from res/fam.crf of THIEF_INSTALL_DIR (local.env); outputs
show game data: keep them out of the repository except as milestone
screenshots.
"""
import argparse
import io
import math
import os
import struct
import sys
import zipfile

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(__file__))
from tagfile import read_tagfile  # noqa: E402
from wrread import read_wr  # noqa: E402


def chunk_body(path, name):
    t = read_tagfile(path)
    c = next(c for c in t["chunks"] if c["name"] == name)
    with open(path, "rb") as f:
        f.seek(c["offset"] + 24)
        return f.read(c["size"])


def read_txlist(path):
    """TXLIST v1.0: size, texture count, family count, families (16 bytes),
    textures (u8 flag, u8 family 1-based, u16, name[16])."""
    b = chunk_body(path, "TXLIST")
    _size, ntex, nfam = struct.unpack_from("<3I", b, 0)
    fams = [b[12 + 16 * i:28 + 16 * i].split(b"\0")[0].decode("latin1") for i in range(nfam)]
    out, o = [], 12 + 16 * nfam
    for _ in range(ntex):
        _flag, fam = b[o], b[o + 1]
        name = b[o + 4:o + 20].split(b"\0")[0].decode("latin1")
        out.append((fams[fam - 1] if fam else "", name))
        o += 20
    return out


def player_start(path):
    """Source of the PlayerFactory link, its P$Position (pos, cell, facing)."""
    link = chunk_body(path, "L$PlayerFac")
    src = struct.unpack_from("<i", link, 4)[0]
    b = chunk_body(path, "P$Position")
    o = 0
    while o < len(b):
        obj, sz = struct.unpack_from("<iI", b, o)
        if obj == src:
            x, y, z, _cell, _hint, bank, pitch, heading = struct.unpack_from("<3f2h3H", b, o + 8)
            return (x, y, z), heading * 360.0 / 65536, pitch * 360.0 / 65536
        o += 8 + sz
    raise ValueError("no start point")


class Textures:
    def __init__(self, crf):
        self.z = zipfile.ZipFile(crf)
        self.names = {n.lower(): n for n in self.z.namelist()}
        self.cache = {}

    def get(self, fam, name):
        key = (fam.lower(), name.lower())
        if key not in self.cache:
            img = None
            for ext in (".pcx", ".gif"):
                n = self.names.get(f"{fam}/{name}{ext}".lower())
                if n:
                    img = Image.open(io.BytesIO(self.z.read(n))).convert("RGB")
                    break
            self.cache[key] = None if img is None else np.asarray(img, dtype=np.float32)
        return self.cache[key]


def render(wr, txlist, tex, eye, heading, pitch, w=640, h=480, fov=90.0, gain=1.0):
    hr, pr = math.radians(heading), math.radians(pitch)
    fwd = np.array([math.cos(hr) * math.cos(pr), math.sin(hr) * math.cos(pr), -math.sin(pr)])
    right = np.array([math.sin(hr), -math.cos(hr), 0.0])
    up = np.cross(right, fwd)
    eye = np.array(eye)
    focal = (w / 2) / math.tan(math.radians(fov) / 2)
    xs, ys = np.meshgrid(np.arange(w) + 0.5 - w / 2, h / 2 - (np.arange(h) + 0.5))
    rays = fwd[None, None] * focal + right[None, None] * xs[..., None] + up[None, None] * ys[..., None]
    zbuf = np.full((h, w), np.inf, dtype=np.float32)
    img = np.zeros((h, w, 3), dtype=np.float32)
    for cell in wr["cells"]:
        verts = np.array(cell["verts"], dtype=np.float64)
        for pi, rp in enumerate(cell["render"]):
            poly = cell["polys"][pi]
            pv = verts[poly["indices"]]
            plane = cell["planes"][poly["plane"]]
            n, d = np.array(plane[:3]), plane[3]
            if n @ eye + d <= 0.01:
                continue  # back face
            cam = (pv - eye) @ np.stack([right, up, fwd]).T
            if (cam[:, 2] < 0.05).all():
                continue
            # clip against the near plane, project
            pts, k = [], len(cam)
            for i in range(k):
                a, b = cam[i], cam[(i + 1) % k]
                if a[2] >= 0.05:
                    pts.append(a)
                if (a[2] >= 0.05) != (b[2] >= 0.05):
                    t = (0.05 - a[2]) / (b[2] - a[2])
                    pts.append(a + t * (b - a))
            if len(pts) < 3:
                continue
            p = np.array(pts)
            sx = p[:, 0] / p[:, 2] * focal + w / 2
            sy = h / 2 - p[:, 1] / p[:, 2] * focal
            x0, x1 = max(int(sx.min()), 0), min(int(math.ceil(sx.max())), w)
            y0, y1 = max(int(sy.min()), 0), min(int(math.ceil(sy.max())), h)
            if x0 >= x1 or y0 >= y1:
                continue
            gx, gy = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
            inside = np.ones(gx.shape, bool)
            area = np.sum(sx * np.roll(sy, -1) - np.roll(sx, -1) * sy)
            for i in range(len(sx)):
                ax, ay, bx, by = sx[i], sy[i], sx[(i + 1) % len(sx)], sy[(i + 1) % len(sx)]
                e = (bx - ax) * (gy - ay) - (by - ay) * (gx - ax)
                inside &= (e * area >= 0)
            if not inside.any():
                continue
            r = rays[y0:y1, x0:x1][inside]
            t = -(n @ eye + d) / (r @ n)
            P = eye + r * t[:, None]
            depth = t * focal  # distance along fwd scaled; monotonic per ray
            zb = zbuf[y0:y1, x0:x1]
            zsel = zb[inside]
            vis = depth < zsel
            if not vis.any():
                continue
            # texture coordinates (draw_surface_texture_only 0x005508D0)
            U, V = np.array(rp["tex_u"]), np.array(rp["tex_v"])
            o = pv[rp["origin"]]
            rel = P - o
            a, b = rel @ U, rel @ V
            uu, vv, uv = U @ U, V @ V, U @ V
            if uv == 0:
                su, sv = a / uu, b / vv
            else:
                det = uu * vv - uv * uv
                su, sv = (a * vv - b * uv) / det, (b * uu - a * uv) / det
            su = su + rp["u_base"] / 4096.0
            sv = sv + rp["v_base"] / 4096.0
            fam, name = txlist[rp["texture"]] if rp["texture"] < len(txlist) else ("", "")
            tx = tex.get(fam, name) if name else None
            if tx is None:
                col = np.full((len(P), 3), 40.0)
            else:
                th, tw = tx.shape[:2]
                ix = np.floor(su * 64).astype(np.int64) % tw
                iy = np.floor(sv * 64).astype(np.int64) % th
                col = tx[iy, ix]
            lm = cell["lightmaps"][pi]
            if lm["w"] and lm["h"]:
                # static map plus every animated light's map (all lights on)
                m = sum(np.frombuffer(mp, np.uint8).reshape(lm["h"], lm["pitch"])[:, :lm["w"]]
                        .astype(np.float32) for mp in lm["maps"])
                lx = su * 4 - lm["u"] - 0.5
                ly = sv * 4 - lm["v"] - 0.5
                lx = np.clip(lx, 0, lm["w"] - 1)
                ly = np.clip(ly, 0, lm["h"] - 1)
                x0i, y0i = np.floor(lx).astype(int), np.floor(ly).astype(int)
                x1i, y1i = np.minimum(x0i + 1, lm["w"] - 1), np.minimum(y0i + 1, lm["h"] - 1)
                fx, fy = lx - x0i, ly - y0i
                m = m.astype(np.float32)
                light = (m[y0i, x0i] * (1 - fx) * (1 - fy) + m[y0i, x1i] * fx * (1 - fy)
                         + m[y1i, x0i] * (1 - fx) * fy + m[y1i, x1i] * fx * fy) / 255.0
            else:
                light = np.ones(len(P))
            shade = col * np.minimum(light * gain, 1.0)[:, None]
            zsel[vis] = depth[vis]
            zb[inside] = zsel
            block = img[y0:y1, x0:x1]
            sel = block[inside]
            sel[vis] = shade[vis]
            block[inside] = sel
    return Image.fromarray(np.clip(img, 0, 255).astype(np.uint8))


def plan(wr, size=800):
    """Top-down plan: floor-facing polygons, brightness from the lightmap."""
    from PIL import ImageDraw
    cells = wr["cells"]
    xs = [v[0] for c in cells for v in c["verts"]]
    ys = [v[1] for c in cells for v in c["verts"]]
    x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
    s = (size - 20) / max(x1 - x0, y1 - y0)
    im = Image.new("RGB", (int((x1 - x0) * s) + 20, int((y1 - y0) * s) + 20), (8, 8, 12))
    dr = ImageDraw.Draw(im)
    polys = []
    for c in cells:
        for pi, rp in enumerate(c["render"]):
            poly = c["polys"][pi]
            n = c["planes"][poly["plane"]]
            if n[2] < 0.7:
                continue
            pv = [c["verts"][i] for i in poly["indices"]]
            lm = c["lightmaps"][pi]
            lum = (sum(lm["maps"][0]) / max(len(lm["maps"][0]), 1)) if lm["maps"] else 128
            polys.append((sum(v[2] for v in pv) / len(pv), pv, lum))
    zmin, zmax = min(p[0] for p in polys), max(p[0] for p in polys)
    for z, pv, lum in sorted(polys, key=lambda p: p[0]):
        k = 0.35 + 0.65 * (z - zmin) / max(zmax - zmin, 1)
        g = min(255, int(lum * 1.6))
        col = (int(g * k), int(g * (0.6 + 0.4 * k)), int(g * (1.1 - 0.5 * k)))
        dr.polygon([(10 + (v[0] - x0) * s, 10 + (y1 - v[1]) * s) for v in pv], fill=col)
    return im, (x0, y1, s)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("mission")
    ap.add_argument("out")
    ap.add_argument("--plan")
    ap.add_argument("--pos", type=float, nargs=3)
    ap.add_argument("--heading", type=float)
    ap.add_argument("--pitch", type=float)
    ap.add_argument("--eye", type=float, default=0.0, help="added to the start z")
    ap.add_argument("--fov", type=float, default=90.0)
    ap.add_argument("--gain", type=float, default=1.0, help="lightmap scale")
    ap.add_argument("--size", default="640x480")
    a = ap.parse_args()
    install = os.environ.get("THIEF_INSTALL_DIR")
    if not install:
        sys.exit("THIEF_INSTALL_DIR not set (source tools/local-env.sh)")
    wr = read_wr(a.mission)
    txlist = read_txlist(a.mission)
    pos, heading, pitch = player_start(a.mission)
    if a.pos:
        pos = tuple(a.pos)
    if a.heading is not None:
        heading = a.heading
    if a.pitch is not None:
        pitch = a.pitch
    eye = (pos[0], pos[1], pos[2] + a.eye)
    w, h = map(int, a.size.split("x"))
    print(f"start {pos} heading {heading:.1f} pitch {pitch:.1f}, eye {eye}")
    tex = Textures(os.path.join(install, "res", "fam.crf"))
    render(wr, txlist, tex, eye, heading, pitch, w, h, a.fov, a.gain).save(a.out)
    if a.plan:
        im, (px, py, s) = plan(wr)
        from PIL import ImageDraw
        dr = ImageDraw.Draw(im)
        cx, cy = 10 + (pos[0] - px) * s, 10 + (py - pos[1]) * s
        hr = math.radians(heading)
        dr.ellipse([cx - 5, cy - 5, cx + 5, cy + 5], outline=(255, 60, 60), width=2)
        dr.line([cx, cy, cx + 18 * math.cos(hr), cy - 18 * math.sin(hr)], fill=(255, 60, 60), width=2)
        im.save(a.plan)


if __name__ == "__main__":
    main()
