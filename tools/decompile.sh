#!/bin/bash
# tools/decompile.sh ARG...: Ghidra pseudo code of Dromed.exe functions on
# stdout (ARG: 0xADDRESS, a string the functions reference, callers:0x...,
# refs:0x...). Output is derived from the binary: read it, never save it into
# the repository.
cd "$(dirname "$0")/.." || exit 1
tools/ghidra_headless.sh run Dromed.exe DecompileRefs.java "$@" 2>&1 |
    awk '/ \(GhidraScript\)/{p=1; sub(/ \(GhidraScript\) */,""); } /\(HeadlessAnalyzer\)/{p=1; next} /^INFO/{next} p{print}' |
    grep -v "ExceptionList\|puStack_8\|pvStack_c\|local_c;\|unaff_FS_OFFSET\|^ *undefined1 \*puStack"
