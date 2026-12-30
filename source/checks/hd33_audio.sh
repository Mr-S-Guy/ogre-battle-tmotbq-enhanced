#!/bin/bash
set -eu
src=$1 build=$2 game=$3 state=$4
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
ulimit -c 0
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd33_audio.c" \
   "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
   $(sdl2-config --libs) -lm -Wl,--wrap=apu_playback,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=run_frame,--wrap=output_queue -o "$tmp/test"
for font in --hd-font "";do
    user=$tmp/play$font
    timeout 40 "$tmp/test" --data "$game" --user "$user" --no-sram --no-mods --load-state "$state" $font
    grep -q '^music=50$' "$user/hd-settings.ini"
    grep -q '^effects=0$' "$user/hd-settings.ini"
    grep -q '^map=4$' "$user/hd-settings.ini"
    grep -q '^combat=2$' "$user/hd-settings.ini"
    HD35_RESTART=1 timeout 20 "$tmp/test" --data "$game" --user "$user" --no-sram --no-mods --load-state "$state" $font
done
