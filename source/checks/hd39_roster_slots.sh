#!/bin/bash
# Arguments are source, build, local installation and the HD38_FIXTURES
# directory from checks/hd38_campaign.sh (regular post-battle saves).
set -eu
src=$(realpath "$1") build=$(realpath "$2") game=$(realpath "$3") states=$(realpath "$4")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd39_roster_slots.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
    -Wl,--wrap=headless_run -o "$tmp/check"
cd "$tmp"
export FIXTURES="$states"
"$tmp/check" --data "$game" --user "$tmp/test" --no-mods --no-sram --headless 1
