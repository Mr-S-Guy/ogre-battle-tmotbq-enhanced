#!/bin/bash
# Linux. Arguments are source, native interpreter build and private game install.
set -euo pipefail
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -Wall -Wextra -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) \
    "$src/checks/hd40_kiss.c" "$build"/CMakeFiles/ogre.dir/src/platform/*.o \
    "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
    -Wl,--wrap=headless_run -o "$tmp/hd40_kiss"
cd "$tmp"
./hd40_kiss --data "$game" --user "$tmp/user" --no-mods --no-sram --headless 1 --interp
