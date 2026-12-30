#!/bin/bash
# Supply a regular title save. All test writes use an empty scratch folder.
set -eu
src=$1 build=$2 game=$3 state=$4
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd34_opening.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm -Wl,--wrap=run_frame -o "$tmp/test"
for delay in ${OFFSETS:-0 188 1010 2610};do
    DELAY=$delay timeout 130 "$tmp/test" --data "$game" --user "$tmp/clean" --no-sram --no-mods --load-state "$state" --headless 11001
done
