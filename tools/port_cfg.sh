#!/usr/bin/env bash
set -euo pipefail

# Writes the config files of the port's game root into DIR, as
# tools/thiefref.sh does for the reference: the GOG installation is
# NewDark (install.cfg names .\patches, cam.cfg carries NewDark's display
# settings), the port reconstructs OldDark 1.37. install.cfg and cam.cfg
# are written here (the port's own text), dark.cfg is the user's
# (THIEF_INSTALL_DIR). user.cfg is only created when missing, so settings
# the game saved stay. Files are DOS text like the originals.
#
#   tools/port_cfg.sh DIR

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT/tools/local-env.sh"
DIR=${1:?usage: tools/port_cfg.sh DIR}
mkdir -p "$DIR"

dos() { sed 's/$/\r/' >"$1"; }

dos "$DIR/install.cfg" <<'EOF'
install_path .\
language german
resname_base .\res
load_path .\
script_module_path .\
movie_path .\movies
EOF
dos "$DIR/cam.cfg" <<'EOF'
game dark
include_user_cfg user.cfg
dark_include_install_cfg install.cfg
trait_cache_flags 2
EOF
[[ -f "$DIR/user.cfg" ]] || dos "$DIR/user.cfg" <<'EOF'
; written by tools/port_cfg.sh
EOF
cp --remove-destination "${THIEF_INSTALL_DIR:?set THIEF_INSTALL_DIR in local.env}/dark.cfg" "$DIR/dark.cfg"
