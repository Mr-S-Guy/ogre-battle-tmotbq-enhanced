#!/bin/bash
# Linux SDL2, native release build. Arguments are source, build, game
# installation root and the generated hd38_campaign fixture directory.
set -euo pipefail
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
export STAGES=$(realpath "$4")
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O1 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$here/hd45_series.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/check"
cd "$tmp"
./check --data "$game" --user "$tmp/user" --no-sram --no-mods \
    --headless 1 --load-state "$STAGES/field_00.state"
