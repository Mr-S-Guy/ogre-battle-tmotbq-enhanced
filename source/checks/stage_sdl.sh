#!/bin/bash
# From a Linux build with SDL2, pass source dir, build dir, install dir.
set -eu
src=$1
build=$2
install=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/stage_sdl.c" \
   "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
   "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
   -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_SetWindowFullscreen,--wrap=run_frame \
   -o "$tmp/stage_sdl"
args=()
while IFS= read -r click; do
    if [ "${click%%:*}" -ge 11000 ]; then break; fi
    args+=(--click "$click")
done < <(python3 "$src/tools/stage_route.py")
"$build/ogre" --data "$install" --user "$tmp/session" --no-sram --no-mods \
    --headless 11000 --save-state "10999:$tmp/map.state" "${args[@]}"
for side in -1 1; do
    SIDE=$side "$tmp/stage_sdl" --data "$install" --user "$tmp/session" --hd-font \
        --load-state "$tmp/map.state" --no-sram --no-mods
    cat "$tmp/session/hd-audio.log"
done
