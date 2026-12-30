#!/bin/bash
set -eu
src=$1
build=$2
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd3.c" "$build/libogre_engine.a" "$build/libogre_res.a" $(sdl2-config --libs) -lm -o "$build/hd3-tests"
SDL_VIDEODRIVER=dummy "$build/hd3-tests"
cc -O2 -I"$src/src" -I"$src/src/core" -I"$src/src/platform" $(sdl2-config --cflags) "$src/checks/controls.c" "$src"/src/platform/{frontend,hdfont,hdfont_data,pacing,audio_output,paths,osd}.c "$src"/src/{ui/ui,res/fsutil,res/png,res/lz,res/crc32}.c -Wl,--wrap=SDL_CreateRenderer,--wrap=output_queue,--wrap=output_depth,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_SetWindowFullscreen $(sdl2-config --libs) -o "$build/hd3-controls"
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy "$build/hd3-controls"
