#!/bin/bash
# Source, native build, installed game, fixture directory.
set -euo pipefail
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
scene=$(realpath "$4/story_24.state")
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O3 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$here/hd46_cinema.c" \
  "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
  $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/check"
cd "$tmp";unset STORY
./check --data "$game" --user "$tmp/user" --no-sram --no-mods --headless 1
STORY="$scene" ./check --data "$game" --user "$tmp/other" --no-sram --no-mods --headless 1
