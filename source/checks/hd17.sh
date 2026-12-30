#!/bin/bash
# Linux, SDL 2.24+ headers and runtime. Use temporary states only.
set -eu
src=$1
build=$2
install=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -DHD17_STANDALONE -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd17.c" \
   "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
   "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
   -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_SetWindowFullscreen,--wrap=run_frame,--wrap=history_save,--wrap=history_load,--wrap=state_save,--wrap=state_load,--wrap=write_png \
   -o "$tmp/hd17"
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
# Create a real, disposable Continue slot. The second boot uses no SRAM.
"$build/ogre" --data "$install" --user "$tmp/slot" --no-mods --headless 550 \
    --load-state "$states/10999.state" --click 100:127,105,h --click 130:143,105,h \
    --click 160:143,105 --click 250:119,103,h --click 260:119,103 \
    --click 400:128,104,h --click 410:128,104
test -s "$tmp/slot/ogre.srm"
for title in saved empty; do
    slot=(--user "$tmp/slot")
    if [ "$title" = empty ]; then slot=(--user "$tmp/empty" --no-sram); fi
    "$build/ogre" --data "$install" "${slot[@]}" --no-mods --headless 1201 \
        --click 200:128,100 --click 500:128,100 --save-state "1200:$tmp/$title.state"
done
for font in hd-font no-hd-font; do
    echo "Testing --$font"
    run() {
        # Each profile starts with the same window and speed preferences.
        rm -f "$tmp/$font/hd-settings.ini"
        SCENE=$1 PROFILE=$2 "$tmp/hd17" --data "$install" --user "$tmp/$font" --"$font" --no-sram --no-mods --load-state "${4:-$states}/$3.state"
    }
    if [ "$font" = no-hd-font ]; then unset HD19_CAPTURES; fi
    # A stale per-user offset must be ignored and left untouched.
    mkdir -p "$tmp/$font"
    printf '%s\n' -16 > "$tmp/$font/hd-menu-y.txt"
    run 0 1 1200
    run 0 4 1200
    test "$(cat "$tmp/$font/hd-menu-y.txt")" = -16
    test -s "$tmp/$font/ogre.state"
    test -s "$(find "$tmp/$font" -name 'ogre_shot_*.png' -print -quit)"
    for i in 0 1 2 3 4 5 6; do run 1 "$i" 4350; done
    for i in 0 1 2 3 4 5 6; do run 4 "$i" 4350; run 4 "$i" 12200; done
    for i in 0 1 2 3 4 5 6; do run 5 "$i" 12200; done
    for i in 1 4 5; do
        run 6 "$i" 12200
        run 7 "$i" 12200
        run 8 "$i" saved "$tmp"
        run 9 "$i" empty "$tmp"
    done
    run 2 4 12200
    run 3 1 10999
done
