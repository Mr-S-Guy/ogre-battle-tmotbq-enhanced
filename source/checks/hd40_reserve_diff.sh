#!/bin/bash
# Native Linux source, build, private game install and one or more
# disposable field or combat checkpoints with an active sound driver.
set -euo pipefail
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
shift 3
if [[ $# -lt 1 ]];then echo "At least one .state fixture is required." >&2;exit 2;fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O3 -Wall -Wextra -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) \
    "$src/checks/hd40_reserve_diff.c" "$build"/CMakeFiles/ogre.dir/src/platform/*.o \
    "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/diff"
for fixture in "$@"; do
    state=$(realpath "$fixture")
    printf 'Checking %s\n' "$(basename "$state")"
    ( cd "$tmp"; ./diff --data "$game" --user "$tmp/user" --no-mods --no-sram \
          --headless 1 --interp --load-state "$state" )
done
