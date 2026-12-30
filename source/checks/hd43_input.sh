#!/bin/bash
# Linux SDL 2.24+ and GNU ld. Pass SOURCE BUILD INSTALL FIELD_00.STATE [--no-hd-font].
# Uses generated stage 0 fixture and isolated profiles. No player writes.
set -eu
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
state=$(realpath "$4")
font=${5:---hd-font}
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -Wall -Wextra -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$here/hd43_input.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
    -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_RenderCopy,--wrap=run_frame \
    -o "$tmp/check"
cd "$tmp"
for profile in 0 1 2; do
    user="$tmp/$profile"
    for pass in 0 1; do
        PAD_INDEX="$profile" TEST_PASS="$pass" ./check --data "$game" --user "$user" --load-state "$state" --no-sram --no-mods "$font"
        grep -qx "show_map_days=$((1-pass))" "$user/hd-settings.ini"
    done
done
# Each family should display its own reveal and hide button hints.
for col in 1 2; do
    test "$(cut -d ' ' -f "$col" [012]/card-test.txt | sort -u | wc -l)" -eq 3
done
