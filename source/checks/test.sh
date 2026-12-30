#!/bin/bash
set -eu
src=$1
base=$2
out=$3
mkdir -p "$out"
inc=(-I"$src/src" -I"$src/src/core" -I"$src/src/platform")
flags=(-O3 -ffunction-sections -fdata-sections)
cc "${flags[@]}" "${inc[@]}" -Dhdfont_init=base_init -Dhdfont_render=baseline -c "$base/src/platform/hdfont.c" -o "$out/base.o"
for build in "$base" "$src"; do
    cc "${flags[@]}" "${inc[@]}" $(sdl2-config --cflags) "$src/checks/check.c" "$build"/src/platform/{frontend,hdfont,hdfont_data,pacing,audio_output,paths,osd}.c "$src"/src/{ui/ui,res/fsutil,res/png,res/lz,res/crc32}.c "$out/base.o" -Wl,--gc-sections,--wrap=SDL_CreateRenderer,--wrap=output_queue,--wrap=output_depth $(sdl2-config --libs) -o "$out/check-$(basename "$build")"
done
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
"$out/check-$(basename "$src")"
for sc in 3 8; do
 for build in "$base" "$src"; do
    echo "Testing $(basename "$build")"
    "$out/check-$(basename "$build")" "$sc" 1 180 || test "$build" = "$base"
    if test "$build" = "$src"; then cat "$out/user/hd-audio.log"; fi
 done
done
