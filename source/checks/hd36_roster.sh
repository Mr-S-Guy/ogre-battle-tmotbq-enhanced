#!/bin/bash
set -eu
src=$1 build=$2 game=$3 state=$4
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd36_roster.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
    -Wl,--wrap=headless_run -o "$tmp/roster"
NAMED_STATE="$tmp/rename.state" "$tmp/roster" --data "$game" --user "$tmp/user" --no-mods --no-sram --headless 1 --load-state "$state"
