#!/bin/bash
set -eu
src=$1 build=$2 game=$3 state=$4
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
ulimit -c 0
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd36_scroll.c" \
   "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
   $(sdl2-config --libs) -lm -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=run_frame,--wrap=output_queue,--wrap=SDL_RenderPresent -o "$tmp/test"
"$tmp/test" --user "$tmp" --data "$game" --hd-font --no-sram --no-mods --load-state "$state"
cat "$tmp/hd-audio.log"
grep -q 'wheel_events=792 ' "$tmp/hd-audio.log"
grep -q 'device_underruns=0 missing_frames=0 ' "$tmp/hd-audio.log"
grep -q 'skipped_presentations=0 ' "$tmp/hd-audio.log"
