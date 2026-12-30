#!/bin/bash
# Linux, SDL2. Supply source dir, build dir, existing game installation.
set -eu
src=$1
build=$2
install=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export CHECKPOINT="$tmp/choice.state" DISPLAY_STATE="$tmp/five.state"
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/new_game.c" \
  "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
  "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
  -Wl,--wrap=headless_run -o "$tmp/new_game"
args=()
while read -r click; do
    if [ "${click%%:*}" -ge 4381 ]; then break; fi
    args+=(--click "$click")
done < <(python3 "$src/tools/stage_route.py")
"$build/ogre" --data "$install" --user "$tmp/session" --no-sram --no-mods \
    --headless 4381 --save-state "4380:$tmp/start.state" "${args[@]}"
"$tmp/new_game" --data "$install" --user "$tmp/session" --no-sram --no-mods \
    --headless 1 --load-state "$tmp/start.state" --hd-font
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/new_game_sdl.c" \
   "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
   "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
   -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_SetWindowFullscreen \
   -o "$tmp/new_game_sdl"
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
for font in hd-font no-hd-font; do
    echo "Testing --$font"
    for view in 0 1 2; do
        for row in 0 1 2; do
            VIEW=$view ROW=$row "$tmp/new_game_sdl" --data "$install" --user "$tmp/session" \
                --load-state "$DISPLAY_STATE" --no-sram --no-mods --"$font"
        done
    done
done
