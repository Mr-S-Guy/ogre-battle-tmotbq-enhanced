#!/bin/bash
set -eu
src=$1
build=$2
cc -O3 -ffunction-sections -fdata-sections -I"$src/src" -I"$src/src/core" -I"$src/src/platform" $(sdl2-config --cflags) "$src/checks/wide_audio.c" "$src/src/game/orders.c" "$src/src/game/map_penalty.c" "$src"/src/platform/{frontend,hdfont,hdfont_data,pacing,audio_output,paths,osd}.c "$src"/src/{ui/ui,res/fsutil,res/png,res/lz,res/lzblock,res/crc32}.c -Wl,--gc-sections,--wrap=SDL_CreateRenderer,--wrap=SDL_SetWindowFullscreen,--wrap=output_queue,--wrap=output_depth $(sdl2-config --libs) -o "$build/hd5audio"
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy "$build/hd5audio"
cat "$build/user/hd-audio.log"
