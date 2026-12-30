#!/bin/bash
# From a Linux build with SDL2, pass source dir, build dir, install dir.
set -eu
src=$1
build=$2
install=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd11.c" \
   "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
   "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
   -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_SetWindowFullscreen,--wrap=run_frame \
   -o "$tmp/hd11"
args=()
while IFS= read -r click; do
    args+=(--click "$click")
done < <(PYTHONPATH="$src/tools" python3 -c 'import army_route as a; print(*a.start_clicks(),sep="\n")')
"$build/ogre" --data "$install" --user "$tmp/session" --no-sram --no-mods --headless 12201 \
    --save-state "10999:$tmp/world.state" --save-state "12200:$tmp/stage.state" "${args[@]}"
"$tmp/hd11" --data "$install" --user "$tmp/session" --hd-font --load-state "$tmp/world.state" --no-sram --no-mods
HD16_STAGE=1 "$tmp/hd11" --data "$install" --user "$tmp/session" --load-state "$tmp/stage.state" --no-sram --no-mods

args=()
while IFS= read -r click; do
    args+=(--click "$click")
done < <(PYTHONPATH="$src/tools" python3 -c 'import stage_route as a; print(*[c for c in a.expand() if int(c.split(":")[0])<11000],sep="\n")')
"$build/ogre" --data "$install" --user "$tmp/session" --no-sram --no-mods --headless 11000 \
    --save-state "10999:$tmp/basic.state" "${args[@]}"
HD16_WORLD=1 "$tmp/hd11" --data "$install" --user "$tmp/session" --hd-font --load-state "$tmp/basic.state" --no-sram --no-mods
