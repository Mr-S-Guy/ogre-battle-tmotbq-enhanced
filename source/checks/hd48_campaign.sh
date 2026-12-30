#!/usr/bin/env bash
# Run against a fresh copy of the untouched hd38_campaign.sh checkpoints.
# Native Linux test. SOURCE BUILD GAME CHECKPOINTS [FIRST [COUNT]]
set -euo pipefail
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
export CHECKPOINTS="$(realpath "$4")" FIRST="${5:-48000}" COUNT="${6:-500}"
temporary=$(mktemp -d)
trap 'rm -rf "$temporary"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy SCRATCH="$temporary/roundtrip.state"
cc -O3 -Wall -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd48_campaign.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$temporary/check"
cd "$temporary"
echo 'seed,result,fields,combats,worlds,saves,loads,reloads,ticks,draws,guide_changes,sample_frames,flags,alias_assignments,locked_attempts,alias_reverts,alias_reads,long_windows,width_changes,input_batches'
./check --data "$game" --user "$temporary/user" --no-sram --no-mods --headless 1
