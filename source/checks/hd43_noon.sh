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
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$here/hd43_noon.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/check"
cd "$tmp"
for rate in 1 2 3 4; do
    RATE="$rate" ./check --data "$game" --user "$tmp/user-$rate" --no-sram --no-mods \
        --headless 1 --load-state "$STAGES/field_00.state"
done
echo "PASS 580 native noons and 1160 before/after tracker checks across four speeds."
