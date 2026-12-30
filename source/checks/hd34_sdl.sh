#!/bin/bash
set -eu
src=$1 build=$2 game=$3 state=$4
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
ulimit -c 0
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd34_sdl.c" \
   "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
   $(sdl2-config --libs) -lm -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=run_frame,--wrap=SDL_GetKeyboardState,--wrap=output_queue -o "$tmp/test"
# Pass title (~60 ticks before its end), story and class slide checkpoints.
for mode in 0 1 2 3 4;do
    case $mode in 0) state=$4;; 1) state=$5;; *) state=$6;; esac
    MODE=$mode timeout 45 "$tmp/test" --data "$game" --user "$tmp/$mode" --no-sram --no-mods --hd-font --load-state "$state"
done
