#!/bin/bash
# Source, native CMake build, game install and generated HD38 fixture
# folder containing field_01.state from hd38_campaign.sh. Set DEFEAT_ALL=1
# for combat_00.state and field_02.state through field_28.state as well.
set -euo pipefail
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
export FIXTURES=$(realpath "$4")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
cc -O2 -g -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) \
    "$src/checks/hd40_defeat.c" "$build"/CMakeFiles/ogre.dir/src/platform/*.o \
    "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/check"
cd "$tmp"
"$tmp/check" --data "$game" --user "$tmp/user" --no-sram --no-mods --headless 1 --load-state "$FIXTURES/field_01.state"

if [[ "${DEFEAT_ALL:-}" == 1 ]]; then
    for k in 0 {2..28}; do
        DEFEAT_STAGE="$k" "$tmp/check" --data "$game" --user "$tmp/user-$k" --no-mods --no-sram --headless 1 --load-state "$FIXTURES/field_01.state"
    done
fi
