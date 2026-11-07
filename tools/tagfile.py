#!/usr/bin/env python3
"""Lists the chunks of a Dark Engine tag file (.mis, .gam, .cow, .sav) as
documented in re/formats/tagfile.md: name, version, offset, size.

Usage: tools/tagfile.py FILE [--grep TEXT]

Reads only the user's own file; prints names and sizes, no contents.
"""
import argparse
import struct


def read_tagfile(path):
    with open(path, "rb") as f:
        d = f.read()
    toc_off, vmaj, vmin = struct.unpack_from("<III", d, 0)
    deadbeef = struct.unpack_from("<I", d, 0x10C)[0]
    count = struct.unpack_from("<I", d, toc_off)[0]
    chunks = []
    for i in range(count):
        raw, off, size = struct.unpack_from("<12sII", d, toc_off + 4 + i * 20)
        name = raw.split(b"\0", 1)[0].decode("latin1")
        hname, cmaj, cmin, _zero = struct.unpack_from("<12sIII", d, off)
        chunks.append({
            "name": name, "offset": off, "size": size, "version": f"{cmaj}.{cmin}",
            "header_ok": hname.split(b"\0", 1)[0].decode("latin1") == name,
        })
    return {"toc": toc_off, "version": f"{vmaj}.{vmin}", "deadbeef": deadbeef == 0xEFBEADDE,
            "chunks": chunks, "size": len(d)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("file")
    ap.add_argument("--grep", default="")
    a = ap.parse_args()
    t = read_tagfile(a.file)
    print(f"{a.file}: {t['size']} bytes, file version {t['version']}, TOC at 0x{t['toc']:X}, "
          f"{len(t['chunks'])} chunks, marker {'ok' if t['deadbeef'] else 'MISSING'}")
    bad = 0
    for c in sorted(t["chunks"], key=lambda c: c["offset"]):
        if a.grep and a.grep.lower() not in c["name"].lower():
            continue
        bad += not c["header_ok"]
        print(f"  0x{c['offset']:08X} {c['size']:9} v{c['version']:7} {c['name']}"
              f"{'' if c['header_ok'] else '  (header name differs)'}")
    if bad:
        print(f"{bad} chunk headers differ from the TOC")


if __name__ == "__main__":
    main()
