#!/bin/bash
# Linux SDL2. Supply source, build and installation root and campaign fixture folder.
set -eu
src=$1 build=$2 game=$3
export STAGES=$(realpath "$4")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd43_days.c" \
   "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
   -Wl,--wrap=headless_run,--wrap=ppu_hd_cells -o "$tmp/font"
"$tmp/font" --data "$game" --user "$tmp/test" --no-sram --no-mods --headless 1 --load-state "$STAGES/field_00.state"
