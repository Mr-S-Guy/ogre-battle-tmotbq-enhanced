#!/usr/bin/env bash
# Linux SDL2 development libraries. Argument is the source root.
set -eu
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
export SDL_VIDEODRIVER=dummy
for desktop in 0 1 2;do
 cc -O1 -ffunction-sections -Wl,--gc-sections -I"$1/src" -I"$1/src/core" -DHD_TEST_DESKTOP=$desktop $(sdl2-config --cflags) "$1/checks/hd49_desktop_names.c" $(sdl2-config --libs) -lm -o "$d/check"
 "$d/check"
done
