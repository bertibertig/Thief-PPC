#!/usr/bin/env python3
"""Test positions in a mission, the same for the reference and the port.

A position is a camera: x y z (world units, z up) and heading, pitch,
bank in degrees. Named positions per mission live in
tests/locations/<mission>.txt ("name x y z heading pitch bank  # note");
the name "start" is always the mission's player start (L$PlayerFac source,
P$Position).

Two ways to get there, in thiefref and in the port:

  view  the engine's camera file (CameraSave/CameraLoad, render/camera.c in
        DromEd 1.37: "%x %x %x %x %x %x" = the bits of the three floats,
        then the angles bank, pitch, heading in 1/65536 turns). DromEd
        loads it with "player_cam_load FILE" in game mode and detaches the
        camera there (a free view, the player stays).
  play  a copy of the mission with the player start moved (P$Position of
        the PlayerFactory source rewritten in place, cell cleared): the
        player object really starts there, with physics and AI.

Usage:
  tools/thiefcam.py list MISSION
  tools/thiefcam.py cam MISSION LOC|X,Y,Z[,H,P,B] -o FILE.cam
  tools/thiefcam.py show FILE.cam
  tools/thiefcam.py add MISSION NAME FILE.cam [NOTE]
  tools/thiefcam.py patch MISSION LOC|X,Y,Z[,H,P,B] -o OUT.mis
  tools/thiefcam.py line MISSION LOC|X,Y,Z[,H,P,B]   x,y,z,h,p,b for configs

MISSION is a name (miss1) or a .mis path; names are looked up in
THIEF_INSTALL_DIR (local.env). Mission copies contain game data: they stay
outside the repository (the thiefref game copy, the port's data folder).
"""
import argparse
import os
import struct
import subprocess
import sys

sys.path.insert(0, os.path.dirname(__file__))
from tagfile import read_tagfile  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LOC_DIR = os.path.join(ROOT, "tests", "locations")

# Player eye above the player object's position (PlayerCamera in first
# person: the head submodel). Measured in thiefref at the training start
# with player_cam_save; see docs/findings.md "Test positions".
EYE_HEIGHT = 1.8


def install_dir():
    d = os.environ.get("THIEF_INSTALL_DIR")
    if not d:
        out = subprocess.run(["bash", "-c", f". '{ROOT}/tools/local-env.sh'; echo \"$THIEF_INSTALL_DIR\""],
                             capture_output=True, text=True).stdout.strip()
        d = out
    if not d:
        sys.exit("thiefcam: THIEF_INSTALL_DIR not set (local.env)")
    return d


def mission_path(m):
    if m.lower().endswith(".mis") and os.path.exists(m):
        return m
    name = os.path.basename(m).lower()
    name = name if name.endswith(".mis") else name + ".mis"
    d = install_dir()
    for f in os.listdir(d):
        if f.lower() == name:
            return os.path.join(d, f)
    sys.exit(f"thiefcam: no {name} in {d}")


def mission_name(m):
    return os.path.splitext(os.path.basename(m))[0].lower()


def chunk(path, name):
    t = read_tagfile(path)
    return next(c for c in t["chunks"] if c["name"] == name)


def start_entry(path):
    """(file offset of the P$Position data, pos, heading, pitch, bank) of
    the PlayerFactory link's source object."""
    with open(path, "rb") as f:
        d = f.read()
    lc = chunk(path, "L$PlayerFac")
    src = struct.unpack_from("<i", d, lc["offset"] + 24 + 4)[0]
    pc = chunk(path, "P$Position")
    o, end = pc["offset"] + 24, pc["offset"] + 24 + pc["size"]
    while o < end:
        obj, sz = struct.unpack_from("<iI", d, o)
        if obj == src:
            x, y, z, _cell, _hint, b, p, h = struct.unpack_from("<3f2h3H", d, o + 8)
            return o + 8, (x, y, z), h * 360.0 / 65536, p * 360.0 / 65536, b * 360.0 / 65536
        o += 8 + sz
    sys.exit(f"thiefcam: no start position in {path}")


def read_locations(mission):
    locs = {}
    f = os.path.join(LOC_DIR, mission + ".txt")
    if os.path.exists(f):
        for line in open(f, encoding="utf-8"):
            line, _, note = line.partition("#")
            v = line.split()
            if len(v) >= 4:
                nums = [float(x) for x in v[1:7]] + [0.0] * (7 - len(v))
                locs[v[0]] = (nums[:3], nums[3], nums[4], nums[5], note.strip())
    return locs


def resolve(mission_arg, loc):
    """LOC name or X,Y,Z[,H,P,B] -> (pos, heading, pitch, bank) of the eye."""
    if "," in loc:
        v = [float(x) for x in loc.split(",")] + [0.0] * 3
        return v[:3], v[3], v[4], v[5]
    if loc == "start":
        _o, pos, h, p, b = start_entry(mission_path(mission_arg))
        return [pos[0], pos[1], pos[2] + EYE_HEIGHT], h, p, b
    locs = read_locations(mission_name(mission_arg))
    if loc not in locs:
        sys.exit(f"thiefcam: no location '{loc}' for {mission_name(mission_arg)} "
                 f"(tests/locations/{mission_name(mission_arg)}.txt)")
    pos, h, p, b, _ = locs[loc]
    return pos, h, p, b


def ang(deg):
    return int(round(deg * 65536.0 / 360.0)) & 0xFFFF


def deg(a):
    a = a & 0xFFFF
    return (a - 65536 if a >= 32768 else a) * 360.0 / 65536


def cam_text(pos, h, p, b):
    bits = [struct.unpack("<I", struct.pack("<f", v))[0] for v in pos]
    return "%x %x %x %x %x %x" % (*bits, ang(b), ang(p), ang(h))


def read_cam(path):
    v = open(path, encoding="latin1").read().split()
    pos = [struct.unpack("<f", struct.pack("<I", int(x, 16) & 0xFFFFFFFF))[0] for x in v[:3]]
    b, p, h = (int(x, 16) for x in v[3:6])
    return pos, deg(h) % 360.0, deg(p), deg(b)


def fmt(pos, h, p, b):
    return "%.2f %.2f %.2f  %.1f %.1f %.1f" % (*pos, h, p, b)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("list"); s.add_argument("mission")
    s = sub.add_parser("cam"); s.add_argument("mission"); s.add_argument("loc"); s.add_argument("-o", required=True)
    s = sub.add_parser("show"); s.add_argument("file")
    s = sub.add_parser("add"); s.add_argument("mission"); s.add_argument("name"); s.add_argument("file")
    s.add_argument("note", nargs="*")
    s = sub.add_parser("patch"); s.add_argument("mission"); s.add_argument("loc"); s.add_argument("-o", required=True)
    s = sub.add_parser("line"); s.add_argument("mission"); s.add_argument("loc")
    a = ap.parse_args()

    if a.cmd == "list":
        m = mission_name(a.mission)
        pos, h, p, b = resolve(a.mission, "start")
        print(f"{'start':16} {fmt(pos, h, p, b)}  # player start (eye)")
        for name, (pos, h, p, b, note) in read_locations(m).items():
            print(f"{name:16} {fmt(pos, h, p, b)}" + (f"  # {note}" if note else ""))
    elif a.cmd == "cam":
        with open(a.o, "w", encoding="latin1") as f:
            f.write(cam_text(*resolve(a.mission, a.loc)))
        print(a.o)
    elif a.cmd == "show":
        print(fmt(*read_cam(a.file)))
    elif a.cmd == "line":
        pos, h, p, b = resolve(a.mission, a.loc)
        print("%.3f,%.3f,%.3f,%.1f,%.1f,%.1f" % (*pos, h, p, b))
    elif a.cmd == "add":
        m = mission_name(a.mission)
        if a.name == "start" or a.name in read_locations(m):
            sys.exit(f"thiefcam: '{a.name}' exists already for {m}")
        pos, h, p, b = read_cam(a.file)
        os.makedirs(LOC_DIR, exist_ok=True)
        with open(os.path.join(LOC_DIR, m + ".txt"), "a", encoding="utf-8") as f:
            f.write(f"{a.name:16} {fmt(pos, h, p, b)}" + (f"  # {' '.join(a.note)}" if a.note else "") + "\n")
        print(f"{a.name}: {fmt(pos, h, p, b)}")
    elif a.cmd == "patch":
        src = mission_path(a.mission)
        pos, h, p, b = resolve(a.mission, a.loc)
        off, *_ = start_entry(src)
        d = bytearray(open(src, "rb").read())
        # The player object stands EYE_HEIGHT below the eye; cell -1 lets
        # the engine find the cell again (ObjPos cell is a cache).
        struct.pack_into("<3f2h3H", d, off, pos[0], pos[1], pos[2] - EYE_HEIGHT, -1, -1,
                         ang(b), ang(0), ang(h))
        with open(a.o, "wb") as f:
            f.write(d)
        print(f"{a.o}: player start {pos[0]:.2f} {pos[1]:.2f} {pos[2] - EYE_HEIGHT:.2f} heading {h:.1f}")


if __name__ == "__main__":
    main()
