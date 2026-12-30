#!/usr/bin/env bash
# Supply an engine source tree, its native build directory, and installed game directory.
set -eu
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
here=$(dirname "$(realpath "$0")")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O1 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$here/hd47_ident.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm -Wl,--wrap=headless_run,--wrap=ppu_render_line -o "$work/ident"
"$work/ident" --data "$game" --user "$work/user" --no-mods --no-sram --headless 1
