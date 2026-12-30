#!/bin/bash
# Source, build, game, HD38 checkpoint directory. Always creates its own profile.
set -eu
src=$(realpath "$1");build=$(realpath "$2");game=$(realpath "$3");states=$(realpath "$4")
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd48_speedview.c" \
 "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
 $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/test"
cd "$tmp"
printf '%s\n' "$states"/combat_*.state | ./test --user "$tmp/user" --no-mods --no-sram --hd-font --headless 1 --data "$game"
