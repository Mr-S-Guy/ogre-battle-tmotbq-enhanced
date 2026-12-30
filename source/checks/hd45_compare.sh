#!/bin/bash
# HD45 source, build, game, fixtures, HD44 source, HD44 build.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
game=$(realpath "$3")
export STAGES=$(realpath "$4")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
for side in new old; do
    if test "$side" = new; then src=$(realpath "$1"); build=$(realpath "$2")
    else src=$(realpath "$5"); build=$(realpath "$6"); fi
    cc -O1 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$here/hd45_compare.c" \
        "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
        $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/$side"
    (cd "$tmp"; SIDE=$side "./$side" --data "$game" --user "$tmp/user-$side" --no-sram --no-mods \
        --headless 1 --load-state "$STAGES/field_00.state")
done
