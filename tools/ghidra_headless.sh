#!/usr/bin/env bash
set -euo pipefail

# Ghidra headless wrapper for the Thief project in re/ghidra/ (git-ignored:
# the database contains the disassembled game). One Ghidra project "Thief"
# holds the OldDark DromEd 1.37 executable and the script modules (*.osm).
#
#   tools/ghidra_headless.sh import [MODULE...]   (re)import + auto-analysis
#                                                 (default: all modules)
#   tools/ghidra_headless.sh run MODULE Script.java [args]
#                                                 run a re/scripts post-script
#   tools/ghidra_headless.sh modules              list the modules
#
# Dromed.exe is imported with its CodeView public names applied before the
# analysis (tools/cv4_symbols.py writes re/ghidra/cv_publics.txt).

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT_DIR/tools/local-env.sh"
GH="${GHIDRA_HOME:-/opt/ghidra}/support/analyzeHeadless"
GAME="${THIEF_INSTALL_DIR:?set THIEF_INSTALL_DIR in local.env}"
DROMED="${THIEF_OLDDARK_EXE:?set THIEF_OLDDARK_EXE in local.env}"
PROJ="$ROOT_DIR/re/ghidra"
MODULES=(Dromed.exe gen.osm convict.osm miss01.osm miss02.osm miss03.osm miss04.osm miss05.osm
         miss06.osm miss07.osm miss09.osm miss10.osm miss11.osm miss12.osm miss13.osm
         miss14.osm miss16.osm)
mkdir -p "$PROJ"

path_of() {
    case "$1" in
        Dromed.exe) echo "$DROMED" ;;
        *) echo "$GAME/$1" ;;
    esac
}

case "${1:-}" in
    import)
        shift
        (( $# )) || set -- "${MODULES[@]}"
        for m in "$@"; do
            f=$(path_of "$m")
            [[ -f "$f" ]] || { echo "no $f" >&2; exit 1; }
            pre=()
            if [[ "$m" == Dromed.exe ]]; then
                python3 "$ROOT_DIR/tools/cv4_symbols.py" "$f" >/dev/null
                pre=(-preScript ApplyCvPublics.java "$PROJ/cv_publics.txt")
            fi
            "$GH" "$PROJ" Thief -import "$f" -overwrite \
                -scriptPath "$ROOT_DIR/re/scripts" "${pre[@]}" -postScript CountFunctions.java
        done ;;
    run)
        shift; m=$1 script=$2; shift 2
        "$GH" "$PROJ" Thief -process "$m" -noanalysis \
            -scriptPath "$ROOT_DIR/re/scripts" -postScript "$script" "$@" ;;
    modules) printf '%s\n' "${MODULES[@]}" ;;
    *) sed -n '4,14p' "$0" | sed 's/^# \{0,1\}//'; exit 1 ;;
esac
