#!/bin/bash
# Native CMake build, source tree first, then build, then game install.
# An optional fourth argument reuses a generated army_route.build_start
# checkpoint for Dragon's Haven. No player saves should be used.
set -euo pipefail
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
cc -O2 -g -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) \
    "$src/checks/hd40_fuzz_inventory.c" "$build"/CMakeFiles/ogre.dir/src/platform/*.o \
    "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/check"
if [[ -n "${4:-}" ]]; then
    stage=$(realpath "$4")
else
    export PYTHONPATH="$src/tools"
    python3 -c 'import sys,army_route;army_route.build_start(*sys.argv[1:])' "$build/ogre" "$game" "$tmp"
    stage=$tmp/start.state
fi
cd "$tmp"
"$tmp/check" --data "$game" --user "$tmp/user" --no-mods --no-sram --headless 1 --load-state "$stage"
