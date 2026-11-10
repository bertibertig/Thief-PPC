#!/usr/bin/env bash
set -euo pipefail

# Windows reference: runs the OldDark Thief Gold 1.37 engine (the DromEd
# build from "tools/OldDark Installs", the full game plus editor) under
# Proton on a private Xvfb display, so it never covers the user's desktop,
# and drives it with xdotool. The install tree (THIEF_INSTALL_DIR) is never
# written to: the game runs from a copy made of real directories and
# symlinked files (cp -rs); NewDark's files are removed from the copy and
# the OldDark executable, its DarkDlgs.dll and config are real copies.
#
#   tools/thiefref.sh start             set up (once) and launch
#   tools/thiefref.sh shot [file.png]   screenshot of the private screen
#   tools/thiefref.sh click X Y [btn]   click at screen coordinates (3 = right)
#   tools/thiefref.sh move X Y          move the mouse
#   tools/thiefref.sh key KEY...        xdotool key names (Escape, Return, alt+g)
#   tools/thiefref.sh type TEXT         type text
#   tools/thiefref.sh hold KEY SECONDS  hold a key (walking: w, a, s, d)
#   tools/thiefref.sh keydown|keyup KEY  press or release a key (a held lean)
#   tools/thiefref.sh view              live read-only window for watching
#   tools/thiefref.sh run SCRIPT        drive the running game from a script
#   tools/thiefref.sh cmd TEXT          DromEd console command (":" key), e.g.
#                                       "add_hp 0", "ai_aware_of_player"
#   tools/thiefref.sh goto LOC          free camera to a test position
#                                       (tools/thiefcam.py: name, "start" or
#                                       x,y,z[,heading,pitch,bank])
#   tools/thiefref.sh where [NAME]      print the camera position; with NAME
#                                       add it to tests/locations/<mission>.txt
#   tools/thiefref.sh wine CMD...       run a program in the reference prefix
#   tools/thiefref.sh status|log|stop|reset
#
# Variables: THIEFREF_DIR (work dir), THIEFREF_DISPLAY (default :80, next to
# Siedler's :79), THIEFREF_RES (screen size, default the game mode),
# THIEFREF_MODE (game screen size, default 640x480), THIEFREF_HW=1 for the
# Direct3D 6 renderer (default 0: software), THIEFREF_DEPTH (game_screen_depth,
# default 16), THIEFREF_STARTUP (DromEd
# commands run at start, default the training mission "load_file miss1.mis;
# game_mode"; "main_menu" for the front end), THIEFREF_AUDIO=1 to hear the game (default: PulseAudio null
# sink thiefref_null), THIEFREF_MOVIES=1 to play the AVI movies (default
# off: no Indeo 5 decoder under Proton; the port's movies are compared with
# ffmpeg's decode instead). THIEFREF_MISSION (default miss1) is the mission
# goto/where/THIEFREF_AT refer to; THIEFREF_AT=LOC starts the player there
# (the game copy's mission gets a moved player start, tools/thiefcam.py
# patch; unset restores the original).

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT_DIR/tools/local-env.sh"
GAME_SRC="${THIEF_INSTALL_DIR:?set THIEF_INSTALL_DIR in local.env (see local.env.example)}"
OLDDARK_EXE="${THIEF_OLDDARK_EXE:?set THIEF_OLDDARK_EXE in local.env}"
OLDDARK_DIR=$(dirname "$OLDDARK_EXE")
PROTON="${PROTON_DIR:?set PROTON_DIR in local.env}/proton"
WORK="${THIEFREF_DIR:?set THIEFREF_DIR in local.env}"
DISP="${THIEFREF_DISPLAY:-:80}"
MODE="${THIEFREF_MODE:-640x480}"
RES="${THIEFREF_RES:-$MODE}"
HW="${THIEFREF_HW:-0}"
STARTUP="${THIEFREF_STARTUP:-load_file miss1.mis;game_mode}"
OUT_DIR="${THIEFREF_OUT_DIR:-$ROOT_DIR/.thiefref-out}"
MISSION="${THIEFREF_MISSION:-miss1}"
AT="${THIEFREF_AT:-}"
GAME="$WORK/game"

export STEAM_COMPAT_DATA_PATH="$WORK/compatdata"
export STEAM_COMPAT_CLIENT_INSTALL_PATH="$WORK/steam"
export WINEPREFIX="$STEAM_COMPAT_DATA_PATH/pfx"
export WINEDEBUG="${WINEDEBUG:--all}"
# Wine's OpenGL-based wined3d for DirectDraw/Direct3D 6 on Xvfb (Mesa llvmpipe).
export PROTON_USE_WINED3D=1 PROTON_NO_ESYNC=1 PROTON_NO_FSYNC=1 SteamGameId=thiefref
export WINEDLLOVERRIDES="ddraw=b;dinput=b;dsound=b;${WINEDLLOVERRIDES:-}"

die() { echo "thiefref: $*" >&2; exit 1; }
xd() { DISPLAY="$DISP" xdotool "$@"; }
xvfb_pid() { cat "$WORK/xvfb.pid" 2>/dev/null || true; }
running() { local p; p=$(xvfb_pid); [[ -n "$p" ]] && kill -0 "$p" 2>/dev/null; }
pwine() { DISPLAY="$DISP" "$PROTON" run "$@"; }

setup_game() {
    [[ -f "$OLDDARK_EXE" ]] || die "no OldDark executable $OLDDARK_EXE"
    if [[ ! -d "$GAME" ]]; then
        mkdir -p "$GAME"
        cp -rs "$GAME_SRC/." "$GAME/"
        # NewDark's executables, wrappers and editors out of the copy: the
        # OldDark engine must load the system's (Wine's) DirectX DLLs.
        rm -rf "$GAME/tools" "$GAME/doc" "$GAME/mods" "$GAME/dbmods" "$GAME/patches"
        rm -f "$GAME"/{THIEF.EXE,DromEd.exe,DromEd.cfg,darkdlgs.dll,darkdlgs.dat,dinput.dll,xinput1_4.dll} \
              "$GAME"/{D3DX9_43.dll,OpenAL32.dll,ffmpeg.dll,fmsel.dll,7z.dll,lgvid.dll,lgvid.ax} \
              "$GAME"/{cam_ext.cfg,cam_mod.ini,goginput.ini,gamepad.ini,lg.ini} "$GAME"/*.dml
        rm -rf "$GAME/Microsoft.VC90.CRT" "$GAME/osm"
        # Real copies of what the game rewrites in place.
        local f
        for f in "$GAME"/*.cfg "$GAME"/*.bnd "$GAME"/saves/*; do
            [[ -L "$f" ]] && cp --remove-destination "$(readlink "$f")" "$f"
        done
        cp "$OLDDARK_DIR/Dromed.exe" "$OLDDARK_DIR/DarkDlgs.dll" "$OLDDARK_DIR/Dromed.cfg" \
           "$OLDDARK_DIR/Menus.cfg" "$OLDDARK_DIR/Default.bnd" "$GAME/"
        rm -rf "$GAME/cmds"; cp -r "$OLDDARK_DIR/Cmds" "$GAME/cmds"
        # OldDark only: the original resources, no NewDark patch archives.
        cat >"$GAME/install.cfg" <<'EOF'
install_path .\
language german
resname_base .\res
load_path .\
script_module_path .\
movie_path .\movies
EOF
    fi
    local w=${MODE%x*} h=${MODE#*x}
    # The game's display settings (cam.cfg reads user.cfg; OldDark knows
    # game_screen_size/_depth, game_full_screen, game_hardware).
    cat >"$GAME/user.cfg" <<EOF
; written by tools/thiefref.sh
game_screen_size $w $h
game_screen_depth ${THIEFREF_DEPTH:-16}
game_full_screen 1
game_hardware $HW
edit_screen_depth 16
safe_texture_manager
$([[ "${THIEFREF_MOVIES:-0}" == 1 ]] && echo ";no_movies" || echo "no_movies")
EOF
    cat >"$GAME/cam.cfg" <<'EOF'
game dark
include_user_cfg user.cfg
editor_include_dromed_cfg dromed.cfg
dark_include_install_cfg install.cfg
trait_cache_flags 2
EOF
    # Test position: the player start of the game copy's mission moved
    # (real file), or the symlink to the original restored.
    local mis; mis=$(find "$GAME" -maxdepth 1 -iname "$MISSION.mis" | head -1)
    [[ -n "$mis" ]] || die "no $MISSION.mis in $GAME"
    if [[ -n "$AT" ]]; then
        python3 "$ROOT_DIR/tools/thiefcam.py" patch "$(find "$GAME_SRC" -maxdepth 1 -iname "$MISSION.mis" | head -1)" \
            "$AT" -o "$mis.tmp" && mv "$mis.tmp" "$mis"
    elif [[ ! -L "$mis" ]]; then
        ln -sf "$(find "$GAME_SRC" -maxdepth 1 -iname "$MISSION.mis" | head -1)" "$mis"
    fi
    # where/goto through keys: the console (':') does not open reliably
    # under Xvfb, a bound key does (user.bnd is the game copy's own file).
    grep -q 'player_cam_save where.cam' "$GAME/user.bnd" ||
        printf '%s\r\n' 'bind j "player_cam_save where.cam"' \
            'bind k "player_cam_load goto.cam"' >>"$GAME/user.bnd"
    # l: the game's own screenshot: screen_dump writes the 8-bit canvas
    # with its palette as dumpNNN.pcx in the game folder, the true
    # picture (Wine's screen output shifts the colours). F10 and Print do
    # not reach the game under Wine.
    grep -q 'bind l screen_dump' "$GAME/user.bnd" ||
        printf '%s\r\n' 'bind l screen_dump' >>"$GAME/user.bnd"
    # Commands DromEd runs at start (Dromed.cfg: edit_script_StartUp).
    tr ';' '\n' <<<"$STARTUP" | sed 's/^ *//' >"$GAME/cmds/StartUp.cmd"
}

setup_prefix() {
    mkdir -p "$STEAM_COMPAT_DATA_PATH" "$STEAM_COMPAT_CLIENT_INSTALL_PATH"
    [[ -f "$WINEPREFIX/system.reg" ]] && return 0
    echo "thiefref: creating Proton prefix $WINEPREFIX ($(basename "$(dirname "$PROTON")"))"
    pwine wineboot -u >"$WORK/wineboot.log" 2>&1 || true
    [[ -f "$WINEPREFIX/system.reg" ]] || die "prefix not created (see $WORK/wineboot.log)"
}

set_audio() {
    # Never audible on the desktop (unless THIEFREF_AUDIO=1): the streams go
    # into the private null sink thiefref_null under their own application
    # name, so the desktop's stream rules for the user's own Thief are never
    # touched.
    export PULSE_PROP="application.name='Thief PPC Reference' application.id=thiefref"
    if [[ "${THIEFREF_AUDIO:-0}" != 1 ]]; then
        pactl list short sinks 2>/dev/null | grep -q '\bthiefref_null\b' ||
            pactl load-module module-null-sink sink_name=thiefref_null \
                sink_properties=device.description=thiefref_null >/dev/null ||
            die "could not create the PulseAudio null sink (pactl)"
        export PULSE_SINK=thiefref_null
    fi
}

start_x() {
    running && return 0
    Xvfb "$DISP" -screen 0 "${RES}x24" -nolisten tcp +extension GLX >"$WORK/xvfb.log" 2>&1 &
    echo $! >"$WORK/xvfb.pid"
    for _ in $(seq 50); do xd getmouselocation >/dev/null 2>&1 && return 0; sleep 0.1; done
    die "Xvfb on $DISP did not come up (see $WORK/xvfb.log)"
}

# Only the reference's own process (its path is below THIEFREF_DIR); the
# user's own THIEF.EXE/DromEd.exe (Heroic, GOG) is never touched.
ref_pids() { pgrep -f -U "$UID" "^[A-Z]:.*$(basename "$WORK").game.Dromed\.exe" || true; }
game_running() { [[ -n "$(ref_pids)" ]]; }

cmd_start() {
    mkdir -p "$WORK" "$OUT_DIR"
    start_x
    setup_game
    setup_prefix
    set_audio
    if game_running; then echo "thiefref: Dromed.exe already running on $DISP"; return 0; fi
    (cd "$GAME" && DISPLAY="$DISP" setsid "$PROTON" run "$GAME/Dromed.exe" >"$WORK/proton.log" 2>&1 &)
    echo "thiefref: started on $DISP ($RES, game $MODE, hardware $HW, startup '$STARTUP', log $WORK/proton.log)."
}

cmd_shot() {
    running || die "not running"
    local file="${1:-$OUT_DIR/shot-$(date +%H%M%S).png}"
    mkdir -p "$(dirname "$file")"
    import -display "$DISP" -window root "$file"
    echo "$file"
}

cmd_view() {
    running || die "not running"
    setsid ffplay -loglevel error -window_title "Thief Windows-Referenz (nur Ansicht)" \
        -f x11grab -framerate 15 -video_size "$RES" -i "$DISP" >/dev/null 2>&1 &
    echo "thiefref: viewer started (pid $!)"
}

# DromEd's console (Default.bnd: "all bind : edit_command"): one command line.
cmd_console() {
    running || die "not running"
    xd key --delay 80 colon
    sleep 0.4
    xd type --delay 40 -- "$*"
    xd key --delay 80 Return
}

cmd_goto() {
    local loc=${1:?goto LOC}
    python3 "$ROOT_DIR/tools/thiefcam.py" cam "$GAME_SRC/$MISSION.mis" "$loc" -o "$GAME/goto.cam" >/dev/null ||
        die "unknown position $loc"
    xd key --delay 80 k
    echo "thiefref: camera at $loc ($(python3 "$ROOT_DIR/tools/thiefcam.py" show "$GAME/goto.cam"))"
}

cmd_where() {
    rm -f "$GAME/where.cam"
    xd key --delay 80 j
    for _ in $(seq 30); do [[ -s "$GAME/where.cam" ]] && break; sleep 0.1; done
    [[ -s "$GAME/where.cam" ]] || die "player_cam_save wrote nothing (game mode?)"
    if [[ -n "${1:-}" ]]; then
        python3 "$ROOT_DIR/tools/thiefcam.py" add "$MISSION" "$1" "$GAME/where.cam" "${@:2}"
    else
        python3 "$ROOT_DIR/tools/thiefcam.py" show "$GAME/where.cam"
    fi
}

cmd_run() {
    # Script lines ('#' starts a comment):
    #   wait SECONDS | key KEY... | click X Y [BUTTON] | move X Y
    #   type TEXT | shot NAME.png (relative to THIEFREF_OUT_DIR) | log TEXT
    #   cmd TEXT (console) | goto LOC | where [NAME] | hold KEY SECONDS
    #   | keydown KEY | keyup KEY
    local script=$1 cmd rest
    running || die "not running"
    [[ -f "$script" ]] || die "no script $script"
    while IFS= read -r line || [[ -n "$line" ]]; do
        line=${line%%#*}
        read -r cmd rest <<<"$line"
        case "$cmd" in
            "") ;;
            wait) sleep "$rest" ;;
            key) xd key --delay 80 $rest ;;
            click) set -- $rest; xd mousemove --sync "$1" "$2" click "${3:-1}" ;;
            move) set -- $rest; xd mousemove --sync "$1" "$2" ;;
            type) xd type --delay 60 -- "$rest" ;;
            shot) cmd_shot "$OUT_DIR/$rest" >/dev/null; echo "thiefref: shot $OUT_DIR/$rest" ;;
            log) echo "thiefref: $rest" ;;
            cmd) cmd_console "$rest" ;;
            hold) set -- $rest; xd keydown "$1"; sleep "$2"; xd keyup "$1" ;;
            keydown|keyup) xd "$cmd" $rest ;;
            goto) cmd_goto $rest ;;
            where) cmd_where $rest ;;
            *) die "unknown script command: $cmd" ;;
        esac
    done <"$script"
}

cmd_stop() {
    pkill -f "^ffplay .*-i $DISP\$" 2>/dev/null || true
    WINEPREFIX="$WINEPREFIX" "${PROTON_DIR}/files/bin/wineserver" -k 2>/dev/null || true
    local p; p=$(xvfb_pid)
    [[ -n "$p" ]] && kill "$p" 2>/dev/null || true
    rm -f "$WORK/xvfb.pid"
    local sink m
    sink=$(pactl list short sinks 2>/dev/null | awk '$2 == "thiefref_null" { print $1 }')
    if [[ -n "$sink" ]] && ! pactl list short sink-inputs 2>/dev/null | awk -v s="$sink" '$2 == s' | grep -q .; then
        m=$(pactl list short modules 2>/dev/null | awk '/sink_name=thiefref_null/ { print $1 }')
        [[ -n "$m" ]] && pactl unload-module "$m" 2>/dev/null || true
    fi
    echo "thiefref: stopped"
}

case "${1:-}" in
    start) cmd_start ;;
    shot) shift; cmd_shot "$@" ;;
    click) running || die "not running"; xd mousemove --sync "$2" "$3" click "${4:-1}" ;;
    move) running || die "not running"; xd mousemove --sync "$2" "$3" ;;
    key) running || die "not running"; shift; xd key --delay 80 "$@" ;;
    type) running || die "not running"; shift; xd type --delay 60 -- "$*" ;;
    view) cmd_view ;;
    run) shift; cmd_run "$1" ;;
    cmd) shift; cmd_console "$*" ;;
    hold) running || die "not running"; xd keydown "$2"; sleep "$3"; xd keyup "$2" ;;
    keydown|keyup) running || die "not running"; xd "$1" "$2" ;;
    goto) shift; running || die "not running"; cmd_goto "$@" ;;
    where) shift; running || die "not running"; cmd_where "$@" ;;
    wine) shift; start_x; setup_prefix; set_audio; pwine "$@" ;;
    log) tail -n "${2:-60}" "$WORK/proton.log" ;;
    status) if running; then echo "Xvfb $DISP up"; p=$(ref_pids); [[ -n "$p" ]] && echo "Dromed.exe pid $p" || echo "Dromed.exe not running"; else echo "stopped"; fi ;;
    stop) cmd_stop ;;
    reset) cmd_stop; rm -rf "$GAME"; echo "thiefref: game copy removed (prefix kept)" ;;
    *) sed -n '4,39p' "$0" | sed 's/^# \{0,1\}//'; exit 1 ;;
esac
