#!/bin/bash
# Realtime SDL dummy device. Use a quiet host for meaningful timing.
# Parameters: source, native build, install, battlefield checkpoint.
set -eu
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
state=$(realpath "$4")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd36_scroll.c" \
 "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
 -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=run_frame,--wrap=output_queue,--wrap=SDL_RenderPresent -o "$tmp/check"
result=0
for font in no-hd-font hd-font;do
    for height in 1080 1440;do
        user="$tmp/$font-$height"
        mkdir -p "$user"
        echo "LIVE $font at ${height}p"
        STALL=1 HEIGHT="$height" "$tmp/check" --user "$user" --data "$game" --"$font" --no-sram --no-mods --load-state "$state"
        log="$user/hd-audio.log"
        cat "$log"
        grep -q 'wheel_events=792 ' "$log" && grep -q 'device_underruns=0 missing_frames=0 ' "$log" && \
         grep -q 'skipped_presentations=0 ' "$log" && grep -q 'queue_errors=0 queue_full=0' "$log" || result=1
    done
done
exit "$result"
