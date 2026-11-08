#!/usr/bin/env python3
"""Reference output for tests/host/wr_test.cpp: the same summary per
mission, computed with tools/tagfile.py and tools/wrread.py. The start
cell is found by testing every cell's planes (no BSP), which checks the
port's BSP walk.

Usage: tests/host/wr_test_ref.py MISSION.mis...
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from tagfile import read_tagfile  # noqa: E402
from wrread import read_wr  # noqa: E402
from thiefcam import start_entry  # noqa: E402


def main():
    for path in sys.argv[1:]:
        t = read_tagfile(path)
        print(f"{os.path.basename(path)}: {len(t['chunks'])} blocks, {sum(c['size'] for c in t['chunks'])} bytes")
        wr = read_wr(path)
        cells = wr["cells"]
        print(f"  wr: {len(cells)} cells, {len(wr['bsp'])} BSP nodes, {wr['num_light']} + {wr['num_dyn']} lights, "
              f"{len(wr['anim_light_to_cell'])} light/cell pairs; read {wr['light_end']} of {wr['size']} bytes "
              f"(the rest is the editor's CSG database)")
        polys = sum(len(c["polys"]) for c in cells)
        render = sum(len(c["render"]) for c in cells)
        portals = sum(len(c["polys"]) - c["portal_start"] for c in cells)
        lm = sum(len(m) for c in cells for l in c["lightmaps"] for m in l["maps"])
        s = 0.0
        for c in cells:
            for v in c["verts"]:
                s += v[0] + v[1] + v[2]
        print(f"  {polys} polygons ({render} rendered, {portals} portals), lightmaps {lm} bytes, vertex sum {s:.3f}")
        _o, pos, *_ = start_entry(path)
        cell = -1
        for i, c in enumerate(cells):
            if all(n[0] * pos[0] + n[2] * pos[2] + n[1] * pos[1] + n[3] >= 0 for n in c["planes"]):
                cell = i
                break
        print(f"  start {pos[0]:.2f} {pos[1]:.2f} {pos[2]:.2f} in cell {cell}")


if __name__ == "__main__":
    main()
