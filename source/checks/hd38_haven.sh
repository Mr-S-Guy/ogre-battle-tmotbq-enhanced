#!/bin/bash
# Linux SDL2 headless integration test. HD38_HAVEN_INTERVAL=1 draws every frame.
set -eu
src=$1 build=$2 game=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd38_haven.c" \
   "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
   -Wl,--wrap=headless_run -o "$tmp/haven"
"$tmp/haven" --data "$game" --user "$tmp/test" --no-sram --no-mods --headless 1
