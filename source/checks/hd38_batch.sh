#!/bin/bash
# Linux offline tests with local game data only. Use absolute paths.
# bash checks/hd38_batch.sh SOURCE BUILD GAME victory FIRST COUNT
# Additional modes: sweep, overview, journey. Sweep and overview require
# the temporary campaign checkpoints as argument 7. Use HD38_FIXTURES
# with hd38_campaign.sh first, or supply snapshots from that script.
set -eu
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
mode=$4
first=${5:-0}
count=${6:-1}
ulimit -c 0
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
case "$mode" in
    victory|journey) ;;
    sweep|overview) export CHECKPOINTS="$(realpath "${7:?specify the directory of states from hd38_campaign.sh}")" ;;
    *) exit 2 ;;
esac
cc -O3 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd38_$mode.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/check"
export FIRST="$first" COUNT="$count" SCRATCH="$tmp/roundtrip.state"
cmd=("$tmp/check" --data "$game" --user "$tmp/user" --no-sram --no-mods --headless 1)
case "$mode" in
    sweep) "${cmd[@]}" ;;
    overview) "${cmd[@]}" --load-state "$CHECKPOINTS/field_00.state" ;;
    victory|journey)
        for ((i=first;i<first+count;i++)); do
            CASE="$i" "${cmd[@]}"
        done ;;
esac
