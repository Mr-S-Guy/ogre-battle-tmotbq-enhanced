#!/bin/bash
# HD46 source, build, installed game, fixtures, HD45 source, HD45 build.
# Run with Linux SDL2 and GNU ld in disposable directories. The comparator
# links each build's engine with its matching PPU for internal row checks.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
game=$(realpath "$3")
export STAGES=$(realpath "$4")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
for old in 1 0; do
    if ((old)); then src=$(realpath "$5"); build=$(realpath "$6")
    else src=$(realpath "$1"); build=$(realpath "$2"); fi
    cc -O2 -DBASELINE="$old" -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$here/hd46_terrain.c" \
        "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
        $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/terrain"
    (cd "$tmp"; ./terrain --data "$game" --user "$tmp/user-$old" --no-sram --no-mods \
        --headless 1 --load-state "$STAGES/field_00.state")
done
