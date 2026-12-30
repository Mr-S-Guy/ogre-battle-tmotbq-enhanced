#!/bin/bash
set -eu
src=$1
build=$2
cc -O2 -I"$src/src" -I"$src/src/core" "$src/checks/hd5.c" "$build/libogre_engine.a" "$build/libogre_res.a" -lm -o "$build/hd5-tests"
"$build/hd5-tests"
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/viewport.c" "$src/src/ui/ui.c" $(sdl2-config --libs) -o "$build/hd5-viewport"
SDL_VIDEODRIVER=dummy "$build/hd5-viewport"
