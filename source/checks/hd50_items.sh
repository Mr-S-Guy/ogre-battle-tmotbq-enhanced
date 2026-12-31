#!/usr/bin/env bash
# Arguments are the source directory, development build, installed game root
# and optionally a compatible state. Use the unmodified US game data.
set -euo pipefail
ulimit -c 0
s=$(realpath "$1")
b=$(realpath "$2")
g=$(realpath "$3")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export ITEM_DIR="$g/data/base" SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
args=()
if [[ -n ${4:-} ]];then args+=(--load-state "$(realpath "$4")");fi
cc -O2 -I"$s/src" -I"$s/src/core" $(sdl2-config --cflags) "$s/checks/hd50_items.c" \
    "$b"/CMakeFiles/ogre.dir/src/platform/*.o "$b"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/check"
"$tmp/check" --data "$g" --user "$tmp/user" --no-mods --no-sram --headless 1 "${args[@]}"
