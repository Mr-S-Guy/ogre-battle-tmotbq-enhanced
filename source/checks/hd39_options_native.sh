#!/bin/bash
# bash checks/hd39_options_native.sh SOURCE BUILD GAME HD38_FIXTURES
# Generate the last argument using hd38_campaign.sh in a fresh directory.
# FAST=1 runs only the pending-input tests.
set -eu
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
fixtures=$(realpath "$4")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
cc -O3 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd39_options_native.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/check"
cd "$tmp"
python3 "$src/tools/late_states.py" "$build/ogre" "$game" "$tmp" music >/dev/null
args=(--headless 1 --no-sram --no-mods --data "$game" --user "$tmp/user" --load-state)
CHECK_MUSIC_LIST=1 ./check "${args[@]}" "$tmp/music.state"
CHECK_FIELD=1 ./check "${args[@]}" "$fixtures/field_00.state"
./check "${args[@]}" "$fixtures/world_00.state"
