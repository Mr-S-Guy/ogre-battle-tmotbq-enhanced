#!/bin/bash
# bash checks/hd40_devices_live.sh SOURCE NATIVE_BUILD INSTALL FIELD_STATE
set -eu
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
state=$(realpath "$4")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=unavailable_test_driver
wrap=()
for x in SDL_CreateRenderer SDL_GetMouseFocus SDL_GetKeyboardFocus SDL_RenderPresent run_frame \
         SDL_OpenAudioDevice SDL_CloseAudioDevice output_queue;do
    wrap+=("-Wl,--wrap=$x")
done
cc -O2 -Wall -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd40_devices_live.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm "${wrap[@]}" -o "$tmp/check"
cd "$tmp"
for font in no-hd-font hd-font;do
    echo "LIVE $font"
    user="$tmp/$font"
    ./check --"$font" --no-sram --no-mods --user "$user" --data "$game" --load-state "$state"
    grep -E 'output_removals=|device_underruns=|queue_full=|skipped_presentations=|max_write_ms=' "$user/hd-audio.log"
    grep -q 'output_removals=3 output_recoveries=4' "$user/hd-audio.log"
    grep -q 'device_underruns=0 missing_frames=0 ' "$user/hd-audio.log"
    grep -q 'skipped_presentations=0 ' "$user/hd-audio.log"
    grep -q 'queue_errors=0 queue_full=0' "$user/hd-audio.log"
done
