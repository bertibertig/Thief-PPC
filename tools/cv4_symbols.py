#!/usr/bin/env python3
"""Reads the CodeView NB11 debug info embedded in an OldDark executable
(DromEd 1.37: debug directory -> CodeView at the end of the file) and writes
the symbol tables the port works from:

  re/symbols/modules.csv    one row per object module: index, library,
                            object name, category, code bytes, functions,
                            source files (from the line tables)
  re/symbols/functions.csv  one row per public code symbol: address, size,
                            module, category, status (todo, todo-asm for
                            x86 assembler modules, library, skip?),
                            name (C++ demangled)
  re/symbols/sources.csv    source file -> module, line count, address range

Usage: tools/cv4_symbols.py [EXE] [OUT_DIR]
       (defaults: THIEF_OLDDARK_EXE from local.env, re/symbols)

Only the debug info is read; no code or data of the game is written out.
"""
import csv
import os
import struct
import subprocess
import sys
from collections import defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

SST_MODULE, SST_SRCMODULE, SST_LIBRARIES, SST_GLOBALPUB = 0x120, 0x127, 0x128, 0x12A
S_PUB32 = 0x1009

# Categories: decide what is reconstructed (game, tech), what is taken from
# elsewhere (crt, import, directx), and what stays out (editor, shock).
EDITOR_HINTS = (
    "edit", "brush", "csg", "gedit", "vbrush", "cmdterm", "dragbox", "ged",
    "lgbrush", "brlist", "brinfo", "brquery", "brundo", "brrend", "medmenu",
    "uiedit", "swappnp", "pnp", "linkdraw", "objlight", "status", "ged_",
    "viewmgr", "vmwincfg", "editbr", "editobj", "editsave", "editmode",
    "editgeom", "editapp", "editplst", "editprop", "editlink", "editsys",
    "editdlgs", "editor", "rendtest", "scrnedit", "txtpnp", "flowpnp", "mnudlg",
    "hilight", "autovbr", "areapnp", "gridpnp", "objpnp", "lightpnp",
    "roomed", "roomtool", "pathedit", "pathvis", "aiedit", "aipthdbg",
    "cvtcode", "dbgshell", "linkedst", "dlgs", "dumpmod", "cmdhelp",
)


def demangle_all(names):
    """MSVC names through llvm-undname (one process for all names)."""
    mangled = [n for n in names if n.startswith("?")]
    out = {}
    if not mangled:
        return out
    try:
        res = subprocess.run(["llvm-undname"], input="\n".join(mangled) + "\n",
                             capture_output=True, text=True, check=False)
    except FileNotFoundError:
        return out
    # llvm-undname echoes each input line, then the result, then a blank line.
    lines = res.stdout.split("\n")
    i = 0
    for name in mangled:
        while i < len(lines) and lines[i] != name:
            i += 1
        if i + 1 < len(lines):
            out[name] = lines[i + 1]
        i += 2
    return out


def plain_name(name):
    """C names: drop the leading underscore and the __stdcall @N suffix."""
    if name.startswith("?"):
        return name
    n = name[1:] if name.startswith("_") else name
    if n.startswith("@"):  # __fastcall
        n = n[1:]
    head, sep, tail = n.rpartition("@")
    if sep and tail.isdigit():
        n = head
    return n


class Image:
    def __init__(self, data):
        self.d = data
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        assert data[pe:pe + 4] == b"PE\0\0"
        nsec = struct.unpack_from("<H", data, pe + 6)[0]
        optsz = struct.unpack_from("<H", data, pe + 20)[0]
        opt = pe + 24
        self.image_base = struct.unpack_from("<I", data, opt + 28)[0]
        ddir = opt + 96
        self.debug_rva, self.debug_size = struct.unpack_from("<II", data, ddir + 6 * 8)
        self.sections = []
        s = opt + optsz
        for i in range(nsec):
            name = data[s:s + 8].rstrip(b"\0").decode("latin1")
            vsize, va, rawsize, rawptr = struct.unpack_from("<IIII", data, s + 8)
            chars = struct.unpack_from("<I", data, s + 36)[0]
            self.sections.append((name, va, vsize, rawptr, rawsize, chars))
            s += 40

    def rva_to_off(self, rva):
        for _, va, vsize, rawptr, rawsize, _ in self.sections:
            if va <= rva < va + max(vsize, rawsize):
                return rawptr + rva - va
        raise ValueError(hex(rva))

    def seg_va(self, seg):
        """CodeView segment numbers are 1-based section indices."""
        return self.image_base + self.sections[seg - 1][1]

    def is_code(self, seg):
        return bool(self.sections[seg - 1][5] & 0x20)

    def codeview(self):
        off = self.rva_to_off(self.debug_rva)
        for i in range(self.debug_size // 28):
            typ, size, rva, ptr = struct.unpack_from("<IIII", self.d, off + i * 28 + 12)
            if typ == 2:
                return ptr, size
        raise SystemExit("no CodeView debug entry")


def pstr(d, off):
    n = d[off]
    return d[off + 1:off + 1 + n].decode("latin1"), off + 1 + n


def parse(path):
    data = open(path, "rb").read()
    img = Image(data)
    base, _ = img.codeview()
    sig = data[base:base + 4]
    if sig != b"NB11":
        raise SystemExit(f"unsupported CodeView signature {sig!r}")
    d = data
    lfo = struct.unpack_from("<I", d, base + 4)[0]
    p = base + lfo
    cbh, cbe, n = struct.unpack_from("<HHI", d, p)[:3]
    p += cbh
    entries = [struct.unpack_from("<HHII", d, p + i * cbe) for i in range(n)]

    libs = []
    modules = {}       # imod -> dict
    pubs = []          # (va, name)
    for t, imod, off, cb in entries:
        q = base + off
        if t == SST_LIBRARIES:
            end = q + cb
            while q < end:
                name, q = pstr(d, q)
                libs.append(name)
        elif t == SST_MODULE:
            _ovl, ilib, cseg, _style = struct.unpack_from("<HHHH", d, q)
            q += 8
            segs = []
            for _ in range(cseg):
                seg, _pad, so, scb = struct.unpack_from("<HHII", d, q)
                q += 12
                segs.append((seg, so, scb))
            name, _ = pstr(d, q)
            modules[imod] = {"imod": imod, "ilib": ilib, "name": name, "segs": segs,
                             "sources": []}
        elif t == SST_SRCMODULE:
            cfile, cseg = struct.unpack_from("<HH", d, q)
            fbases = struct.unpack_from(f"<{cfile}I", d, q + 4)
            for fb in fbases:
                f = q + fb
                fcseg = struct.unpack_from("<H", d, f)[0]
                lbases = struct.unpack_from(f"<{fcseg}I", d, f + 4)
                ranges = [struct.unpack_from("<II", d, f + 4 + 4 * fcseg + 8 * k)
                          for k in range(fcseg)]
                fname, _ = pstr(d, f + 4 + 12 * fcseg)
                lines = 0
                seg_of = 0
                for lb in lbases:
                    seg_of, cpair = struct.unpack_from("<HH", d, q + lb)
                    lines += cpair
                lo = min((r[0] for r in ranges), default=0)
                hi = max((r[1] for r in ranges), default=0)
                modules.setdefault(imod, {"imod": imod, "name": "?", "segs": [],
                                          "ilib": 0, "sources": []})
                modules[imod]["sources"].append((fname, lines, seg_of, lo, hi))
        elif t == SST_GLOBALPUB:
            _sh, _ah, cbsym, _cbsh, _cbah = struct.unpack_from("<HHIII", d, q)
            q += 16
            end = q + cbsym
            while q < end:
                rl, rt = struct.unpack_from("<HH", d, q)
                if rt == S_PUB32:
                    _ti, so, seg = struct.unpack_from("<IIH", d, q + 4)
                    name, _ = pstr(d, q + 14)
                    if 0 < seg <= len(img.sections) and img.is_code(seg):
                        pubs.append((img.seg_va(seg) + so, name, seg))
                q += rl + 2
    return img, libs, modules, pubs


def classify(mod, lib):
    name = mod["name"].lower().replace("/", "\\")
    obj = name.rsplit("\\", 1)[-1]
    stem = obj.rsplit(".", 1)[0]
    lib = lib.lower()
    if name.endswith(".dll") or (not name.endswith(".obj") and lib.endswith(".lib")
                                  and ("kernel32" in lib or "user32" in lib)):
        return "import"
    if "\\intel\\" in name or "msvcrt" in lib or "libc" in lib or "\\crt\\" in name \
            or "st_obj" in name or "oldnames" in lib or "libcmt" in lib:
        return "crt"
    if stem.endswith("_i") or "guid" in stem or "uuid" in lib or "dxguid" in lib \
            or "strmif" in stem or "odliids" in stem or "strmbase" in lib:
        return "directx"
    if "\\prj\\tech\\" in name or name.startswith("x:"):
        return "tech"
    if stem.startswith("shk"):
        return "shock"
    if any(h in stem for h in EDITOR_HINTS):
        return "editor?"
    if "\\src\\" in name or "campatch" in name:
        return "game"
    return "other"


def tech_lib(path):
    p = path.lower().replace("/", "\\").split("\\")
    if "libsrc" in p:
        return p[p.index("libsrc") + 1]
    if "winsrc" in p:
        return "winsrc\\" + p[p.index("winsrc") + 1]
    return ""


def main():
    sys.path.insert(0, os.path.join(ROOT, "tools"))
    exe = sys.argv[1] if len(sys.argv) > 1 else os.environ.get("THIEF_OLDDARK_EXE")
    if not exe:
        env = os.path.join(ROOT, "local.env")
        if os.path.exists(env):
            for line in open(env):
                if line.startswith("THIEF_OLDDARK_EXE="):
                    exe = line.split("=", 1)[1].strip().strip('"')
    if not exe:
        raise SystemExit("usage: cv4_symbols.py EXE [OUT_DIR]")
    out_dir = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "re", "symbols")
    os.makedirs(out_dir, exist_ok=True)

    img, libs, modules, pubs = parse(exe)

    # Address ranges of each module's code contributions.
    ranges = []
    for m in modules.values():
        lib = libs[m["ilib"]] if 0 <= m["ilib"] < len(libs) else ""
        m["lib"] = lib
        m["cat"] = classify(m, lib)
        m["code"] = 0
        for seg, so, scb in m["segs"]:
            if 0 < seg <= len(img.sections) and img.is_code(seg):
                va = img.seg_va(seg) + so
                ranges.append((va, va + scb, m["imod"]))
                m["code"] += scb
    ranges.sort()

    def module_at(va):
        lo, hi = 0, len(ranges)
        while lo < hi:
            mid = (lo + hi) // 2
            if ranges[mid][1] <= va:
                lo = mid + 1
            else:
                hi = mid
        if lo < len(ranges) and ranges[lo][0] <= va < ranges[lo][1]:
            return ranges[lo]
        return None

    # Language of each module from its source files: the x86 assembler
    # modules (texture mappers, surface cache, fixed point) are rewritten
    # for the PowerPC, not reconstructed line by line.
    for m in modules.values():
        exts = {s[0].rsplit(".", 1)[-1].lower() for s in m["sources"]}
        m["lang"] = "asm" if "asm" in exts else "c++" if "cpp" in exts else \
            "c" if "c" in exts else ""

    pubs.sort()
    names = demangle_all([n for _, n, _ in pubs])
    rows = []
    for i, (va, name, seg) in enumerate(pubs):
        r = module_at(va)
        end = r[1] if r else va
        if i + 1 < len(pubs) and pubs[i + 1][0] < end:
            end = pubs[i + 1][0]
        m = modules.get(r[2]) if r else None
        cat = m["cat"] if m else "unknown"
        status = "todo" if cat in ("game", "tech", "editor?", "other") else "library"
        if cat in ("shock", "editor?"):
            status = "skip?"
        elif status == "todo" and m is not None and m["lang"] == "asm":
            status = "todo-asm"
        # C++ names demangled (the signature is all the mangled form adds),
        # C names without underscore and @N.
        rows.append({
            "address": f"0x{va:08X}", "size": end - va,
            "module": m["name"].rsplit("\\", 1)[-1] if m else "",
            "category": cat, "status": status,
            "name": names.get(name) or plain_name(name),
        })
        if m is not None:
            m.setdefault("nfunc", 0)
            m["nfunc"] += 1

    # Raw mangled names for the Ghidra import (re/ghidra/ is git-ignored);
    # Ghidra's Microsoft demangler turns them into namespaces and signatures.
    gdir = os.path.join(ROOT, "re", "ghidra")
    os.makedirs(gdir, exist_ok=True)
    with open(os.path.join(gdir, "cv_publics.txt"), "w") as f:
        for va, name, _ in pubs:
            f.write(f"{va:08X} {name}\n")

    with open(os.path.join(out_dir, "functions.csv"), "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
        w.writeheader()
        w.writerows(rows)

    with open(os.path.join(out_dir, "modules.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["imod", "object", "lib", "category", "language", "code_bytes",
                    "functions", "source_files", "path"])
        for m in sorted(modules.values(), key=lambda m: m["imod"]):
            srcs = sorted({s[0].replace("/", "\\").rsplit("\\", 1)[-1] for s in m["sources"]})
            w.writerow([m["imod"], m["name"].rsplit("\\", 1)[-1], tech_lib(m["name"]),
                        m["cat"], m["lang"], m["code"], m.get("nfunc", 0), " ".join(srcs),
                        m["name"]])

    with open(os.path.join(out_dir, "sources.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["source", "object", "category", "lines", "start", "end"])
        for m in sorted(modules.values(), key=lambda m: m["imod"]):
            for fname, lines, seg, lo, hi in m["sources"]:
                va = img.seg_va(seg) if 0 < seg <= len(img.sections) else 0
                w.writerow([fname, m["name"].rsplit("\\", 1)[-1], m["cat"], lines,
                            f"0x{va + lo:08X}" if va else "", f"0x{va + hi:08X}" if va else ""])

    # Summary.
    by = defaultdict(lambda: [0, 0, 0])
    for m in modules.values():
        by[m["cat"]][0] += 1
        by[m["cat"]][1] += m["code"]
        by[m["cat"]][2] += m.get("nfunc", 0)
    print(f"{exe}: {len(modules)} modules, {len(pubs)} code symbols, {len(libs)} libraries")
    print(f"{'category':10} {'modules':>8} {'code bytes':>11} {'functions':>10}")
    for cat, (nm, cb, nf) in sorted(by.items(), key=lambda kv: -kv[1][1]):
        print(f"{cat:10} {nm:8} {cb:11} {nf:10}")


if __name__ == "__main__":
    main()
