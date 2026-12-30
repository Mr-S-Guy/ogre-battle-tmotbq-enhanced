#!/bin/bash
# Linux SDL2. Supply source, build and installation root and field_00.state.
set -eu
src=$1 build=$2 game=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 ${HD42_FLAGS:-} -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd42_manual.c" \
   "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
   -Wl,--wrap=headless_run -o "$tmp/font"
"$tmp/font" --data "$game" --user "$tmp/test" --no-sram --no-mods --headless 1 --load-state "$4"
