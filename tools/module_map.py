#!/usr/bin/env python3
"""Draws the code map of the reconstructed executable from
re/symbols/modules.csv (tools/cv4_symbols.py): one rectangle per object
module, area = code bytes, grouped and coloured by category, the largest
modules labelled. Usage: tools/module_map.py [OUT.png]
"""
import csv
import os
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

COLORS = {
    "game": "#4C8BF5", "tech": "#2EAD6B", "shock": "#A0A0A0", "editor?": "#E8A33D",
    "crt": "#C25B5B", "directx": "#8E6CC9", "import": "#8E6CC9", "other": "#666666",
}
LABELS = {
    "game": "Game (src\\, reconstruct)", "tech": "Tech libraries (reconstruct)",
    "shock": "System Shock 2 modules (skip)", "editor?": "Editor (skip)",
    "crt": "MSVC runtime (replace)", "directx": "DirectX GUIDs / imports",
}


def squarify(values, x, y, w, h):
    """Squarified treemap (Bruls et al.) for values sorted descending."""
    rects = []
    values = list(values)
    total = sum(v for v, _ in values)
    if total <= 0:
        return rects
    scale = w * h / total
    items = [(v * scale, k) for v, k in values]

    def worst(row, side):
        s = sum(a for a, _ in row)
        return max(max(side * side * a / (s * s), (s * s) / (side * side * a)) for a, _ in row)

    while items:
        side = min(w, h)
        row = [items.pop(0)]
        while items and worst(row + [items[0]], side) <= worst(row, side):
            row.append(items.pop(0))
        s = sum(a for a, _ in row)
        if w >= h:
            cw = s / h
            cy = y
            for a, k in row:
                rects.append((x, cy, cw, a / cw, k))
                cy += a / cw
            x += cw
            w -= cw
        else:
            ch = s / w
            cx = x
            for a, k in row:
                rects.append((cx, y, a / ch, ch, k))
                cx += a / ch
            y += ch
            h -= ch
    return rects


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "docs", "module-map.png")
    mods = []
    with open(os.path.join(ROOT, "re", "symbols", "modules.csv")) as f:
        for r in csv.DictReader(f):
            cb = int(r["code_bytes"])
            if cb > 0 and r["category"] != "import":
                mods.append(r)
    by_cat = {}
    for m in mods:
        by_cat.setdefault(m["category"], []).append(m)
    cats = sorted(by_cat, key=lambda c: -sum(int(m["code_bytes"]) for m in by_cat[c]))

    fig, ax = plt.subplots(figsize=(16, 9), dpi=100)
    W, H = 160.0, 90.0
    top = squarify([(sum(int(m["code_bytes"]) for m in by_cat[c]), c) for c in cats], 0, 0, W, H)
    for cx, cy, cw, ch, cat in top:
        ms = sorted(by_cat[cat], key=lambda m: -int(m["code_bytes"]))
        inner = squarify([(int(m["code_bytes"]), m) for m in ms], cx, cy, cw, ch)
        for x, y, w, h, m in inner:
            ax.add_patch(Rectangle((x, y), w, h, facecolor=COLORS.get(cat, "#666"),
                                   edgecolor="white", linewidth=0.3))
            if w > 6 and h > 2.2:
                name = m["object"].rsplit(".", 1)[0]
                ax.text(x + w / 2, y + h / 2, name, ha="center", va="center",
                        fontsize=min(9, max(5, w * 0.9)), color="white")
        ax.add_patch(Rectangle((cx, cy), cw, ch, fill=False, edgecolor="black", linewidth=1.5))
    ax.set_xlim(0, W)
    ax.set_ylim(H, 0)
    ax.axis("off")
    total = sum(int(m["code_bytes"]) for m in mods)
    handles = []
    for c in cats:
        cb = sum(int(m["code_bytes"]) for m in by_cat[c])
        nf = sum(int(m["functions"]) for m in by_cat[c])
        handles.append(Rectangle((0, 0), 1, 1, color=COLORS.get(c, "#666"),
                                 label=f"{LABELS.get(c, c)}: {len(by_cat[c])} modules, "
                                       f"{cb / 1024:.0f} KB, {nf} functions"))
    ax.legend(handles=handles, loc="upper center", bbox_to_anchor=(0.5, -0.01), ncol=2,
              fontsize=10, frameon=False)
    ax.set_title(f"Thief Gold 1.37 (OldDark DromEd) — code by object module from the "
                 f"CodeView debug info ({total / 1024 / 1024:.2f} MB, {len(mods)} modules)",
                 fontsize=13)
    fig.tight_layout()
    fig.savefig(out)
    print(out)


if __name__ == "__main__":
    main()
