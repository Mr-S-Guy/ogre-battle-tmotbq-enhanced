#!/bin/bash
# Linux. Arguments: source, build, game, 74600.state, directory of
# normal encounter checkpoints, world_28.state, editor unit.state.
set -euo pipefail
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
export ICE=$(realpath "$4") FIRE=$(realpath "$5/bc4.state") BOLT=$(realpath "$5/8g.state") TORNADO=$(realpath "$5/bc2.state") WORLD=$(realpath "$6") EDITOR=$(realpath "$7")
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -Wall -Wno-misleading-indentation -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$here/hd46_motion.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm -Wl,--wrap=headless_run,--wrap=ppu_render_line -o "$tmp/check"
cd "$tmp"
./check --data "$game" --user "$tmp/user" --no-sram --no-mods --headless 1
