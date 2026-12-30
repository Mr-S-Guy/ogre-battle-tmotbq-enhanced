#!/bin/bash
# Linux, SDL 2.24+ headers and runtime. Use temporary states only.
set -eu
src=$1
build=$2
install=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd27.c" \
   "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
   "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
   -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_SetWindowFullscreen,--wrap=run_frame,--wrap=pace_fast,--wrap=state_save,--wrap=state_load,--wrap=write_png,--wrap=SDL_GetKeyboardState \
   -o "$tmp/hd27"
# Use states from the same reproducible routes as hd25.sh. No game data is included.
states=${HD25_TEST_STATES:-$tmp}
if [ "$states" = "$tmp" ]; then
    HD27_PREPARE_ONLY=1 python3 "$src/checks/hd25_routes.py" "$src" "$build/ogre" "$install" "$tmp" "$tmp/hd27"
fi
check() {
    echo "$1 / $2 / $3 / $4 / $5"
    CASE=$1 PROFILE=$3 SCENE=$4 "$tmp/hd27" --data "$install" --user "$tmp/session" --no-sram --no-mods \
        --load-state "$states/$2.state" --"$5"
}
for profile in 1 4 5;do
    check hold 24/12200 "$profile" 5 hd-font
    check clock 24/12200 "$profile" 8 no-hd-font
    check new 24/4350 "$profile" 8 hd-font
    check rename viewmember "$profile" 5 no-hd-font
done
for mode in 5 8; do
    check pan 24/12200 1 "$mode" hd-font
    check target target 1 "$mode" no-hd-font
    check world world 1 "$mode" hd-font
done
check keys 24/12200 1 5 no-hd-font
