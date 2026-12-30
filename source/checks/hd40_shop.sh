#!/usr/bin/env bash
# Native interpreter build on Linux. Arguments are source, build, install.
set -eu
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
unset SHOP_PROBE SHOP_ALTERNATE
cc -O2 -Wall -Wextra -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) \
    "$src/checks/hd40_shop.c" "$build"/CMakeFiles/ogre.dir/src/platform/*.o \
    "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
    -Wl,--wrap=run_frame,--wrap=mmio_read,--wrap=mmio_write -o "$tmp/check"
cd "$tmp"
python3 "$src/checks/hd40_shop.py" "$tmp/check" "$game"
