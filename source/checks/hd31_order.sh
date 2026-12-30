#!/bin/bash
# Confirm battlefield orders at 4x in both viewport modes.
set -eu
src=$1
build=$2
install=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd29_order.c" \
   "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
   "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
   -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_SetWindowFullscreen,--wrap=run_frame,--wrap=state_save,--wrap=state_load,--wrap=write_png,--wrap=SDL_GetKeyboardState \
   -o "$tmp/hd29_order"
states=${HD17_TEST_STATES:-$tmp}
if [ "$states" = "$tmp" ]; then
    args=()
    while IFS= read -r click; do
        if [ "${click%%:*}" -lt 12200 ]; then args+=(--click "$click"); fi
    done < <(PYTHONPATH="$src/tools" python3 -c 'import army_route as a; print(*a.start_clicks(),sep="\n")')
    "$build/ogre" --data "$install" --user "$tmp/start" --no-sram --no-mods --headless 12201 \
      --save-state "1200:$tmp/1200.state" --save-state "4350:$tmp/4350.state" \
      --save-state "10999:$tmp/10999.state" --save-state "12200:$tmp/12200.state" "${args[@]}"
fi

game(){ "$build/ogre" --data "$install" --user "$tmp/start" --no-sram --no-mods --no-hd-font "$@"; }
game --headless 106 --load-state "$states/12200.state" --click 10:126,108 --click 60:118,120 --save-state 105:"$tmp/funit.state"
echo '5 8 A' >"$tmp/choose"
game --headless 90 --load-state "$tmp/funit.state" --script "$tmp/choose" --save-state 89:"$tmp/move.state"
game --headless 90 --load-state "$tmp/move.state" --script "$tmp/choose" --save-state 89:"$tmp/target.state"
for n in 1 4 5;do
  for mode in 5 8;do
    user="$tmp/$n-$mode"
    mkdir -p "$user"
    printf 'map=4\n' > "$user/hd-settings.ini"
    SCENE=$mode PROFILE=$n "$tmp/hd29_order" --data "$install" --user "$user" --hd-font --no-sram --no-mods --load-state "$tmp/target.state"
  done
done
