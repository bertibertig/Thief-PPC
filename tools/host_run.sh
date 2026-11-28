#!/usr/bin/env bash
set -euo pipefail

# Builds the port (the sources of retro68/CMakeLists.txt) as a 32-bit
# headless Linux program with Platform/host.c instead of the SDL shell, and
# runs it against a host bundle: the game root (THIEF_INSTALL_DIR) as real
# directories with symlinked files. A debugging aid (gdb, fast turnaround);
# the PowerBook stays the reference. See Platform/host.c for the THIEF_*
# variables. Dark/main.cpp is built with THIEF_HOST, which leaves out its
# lgalloc part (lgalloc as the C library's malloc): the host keeps glibc's
# allocator (lgalloc has tests/host/lgalloc_test.cpp).
#
#   tools/host_run.sh [--gdb] [--build-only]

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT/tools/local-env.sh"
GDB=0
BUILD_ONLY=0
for arg in "$@"; do
    case "$arg" in
        --gdb) GDB=1 ;;
        --build-only) BUILD_ONLY=1 ;;
        *) sed -n '4,12p' "$0" | sed 's/^# \{0,1\}//'; exit 1 ;;
    esac
done
OUT="${THIEF_HOST_BUILD:-$ROOT/.host-out}"
P="$ROOT/retro68"
mkdir -p "$OUT/obj"

INC=(-iquote "$P/Platform" -iquote "$P/third_party/zlib-1.1.3" -iquote "$P/third_party/indeo" -idirafter "$P/Platform/win32-include"
     -I "$P/Platform/rave-host")
for d in "$P"/Tech/*/ "$P"/Dark/ "$P"/Osm/; do INC+=(-iquote "${d%/}"); done
DEFS=(-DTHIEF_LANGUAGE_GERMAN=1 -DTHIEF_DEBUG_BUILD=1)
CFLAGS=(-m32 -g -O0 -std=gnu99 -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -Wall -Wextra -Wno-unused-parameter)
CXXFLAGS=(-m32 -g -O0 -std=gnu++98 -fshort-wchar -finput-charset=ISO-8859-1 -Wall -Wno-unused-parameter)

# Source lists from CMakeLists.txt.
list() { sed -n "/^set($1/,/^)/p" "$P/CMakeLists.txt" | sed '1d;$d;/^ *#/d;s/^ *//'; }
mapfile -t PLATFORM < <(list THIEF_PLATFORM_SOURCES; list THIEF_PLATFORM_CXX_SOURCES)
mapfile -t ZLIB < <(list THIEF_ZLIB_SOURCES)
mapfile -t INDEO < <(list THIEF_INDEO_SOURCES)
mapfile -t TECH < <(list THIEF_TECH_C_SOURCES; list THIEF_TECH_CXX_SOURCES)
mapfile -t GAME < <(list THIEF_GAME_C_SOURCES; list THIEF_GAME_SOURCES)

OBJS=()
compile() { # compiler source flags...
    local cc=$1 src=$2 obj="$OUT/obj/$(echo "$2" | tr '/' '_').o"
    shift 2
    if [ ! -f "$obj" ] || [ "$P/$src" -nt "$obj" ] ||
       [ -n "$(find "$P/Platform" "$P/Tech" "$P/Dark" "$P/Osm" -name '*.h' -newer "$obj" -print -quit)" ]; then
        "$cc" "$@" "${DEFS[@]}" "${INC[@]}" -c "$P/$src" -o "$obj"
    fi
    OBJS+=("$obj")
}
for f in "${PLATFORM[@]}" Platform/host.c Platform/rave_host.c; do
    case "$f" in
        # Mac shell only (host.c runs its own input scripts).
        Platform/sdl.c|Platform/rave_mac.c|Platform/sdl2_gl_stub.c|Platform/thief_autotest.c) ;;
        *.cpp) compile g++ "$f" "${CXXFLAGS[@]}" -Wextra ;;
        *) compile gcc "$f" "${CFLAGS[@]}" ;;
    esac
done
for f in "${ZLIB[@]}"; do compile gcc "$f" -m32 -g -O0 -std=gnu89 -w; done
for f in "${INDEO[@]}"; do
    compile gcc "$f" -m32 -g -O2 -std=gnu99 -w -I "$P/third_party/indeo/compat" -I "$P/third_party/indeo"
done
for f in "${TECH[@]}"; do
    case "$f" in
        *.c) compile gcc "$f" "${CFLAGS[@]}" -finput-charset=ISO-8859-1 ;;
        *) compile g++ "$f" "${CXXFLAGS[@]}" ;;
    esac
done
for f in "${GAME[@]}"; do
    case "$f" in
        Dark/main.cpp) compile g++ "$f" "${CXXFLAGS[@]}" -DTHIEF_HOST ;;
        *.c) compile gcc "$f" "${CFLAGS[@]}" -finput-charset=ISO-8859-1 ;;
        *) compile g++ "$f" "${CXXFLAGS[@]}" ;;
    esac
done
g++ -m32 -g -o "$OUT/thiefhost" "${OBJS[@]}" -lm
[ "$BUILD_ONLY" = 1 ] && exit 0

BUNDLE="$OUT/bundle"
if [ ! -e "$BUNDLE/.complete" ]; then
    # The game root as on the Mac: real directories, symlinked files; the
    # config files the game may write are real copies.
    mkdir -p "$BUNDLE"
    cp -rs "${THIEF_INSTALL_DIR:?set THIEF_INSTALL_DIR in local.env}/." "$BUNDLE/"
    for f in "$BUNDLE"/*.cfg "$BUNDLE"/*.ini; do
        [ -L "$f" ] && cp --remove-destination "$(readlink "$f")" "$f"
    done
    # OldDark's game root: no NewDark patch archives, the port's config.
    rm -rf "$BUNDLE/patches"
    "$ROOT/tools/port_cfg.sh" "$BUNDLE"
    touch "$BUNDLE/.complete"
fi

if [ "$GDB" = 1 ]; then
    exec env THIEF_ROOT="$BUNDLE" gdb -batch -ex run -ex bt --args "$OUT/thiefhost"
fi
exec env THIEF_ROOT="$BUNDLE" "$OUT/thiefhost"
