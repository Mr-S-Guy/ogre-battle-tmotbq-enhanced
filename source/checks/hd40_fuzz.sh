#!/bin/bash
# HD40, native CMake build with SDL 2.24+. Arguments are the source tree,
# build directory, base install and a generated field_01.state checkpoint
# (see hd38_campaign.sh). Never use a player save. Only temporary user dirs.
set -euo pipefail
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
stage=$(realpath "$4")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
cc -std=gnu11 -O2 -g -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) \
    "$src/checks/hd40_fuzz.c" "$build"/CMakeFiles/ogre.dir/src/platform/*.o \
    "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm -Wl,--wrap=headless_run \
    ${FUZZ_FLAGS:-} -o "$tmp/check"
cd "$tmp"
for mode in ${FUZZ_MODES:-classes night menu roster}; do
    FUZZ_MODE="$mode" "$tmp/check" --data "$game" --user "$tmp/$mode" --no-sram --no-mods --headless 1 --load-state "$stage"
done
