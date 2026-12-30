#!/bin/bash
# Linux, SDL 2.24+ headers and runtime. Use temporary states only.
set -eu
src=$1
build=$2
install=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd23.c" \
   "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
   "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
   -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_SetWindowFullscreen,--wrap=run_frame,--wrap=pace_fast,--wrap=state_save,--wrap=state_load,--wrap=write_png \
   -o "$tmp/hd23"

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
game() { "$build/ogre" --data "$install" --no-mods "$@"; }
scene() {
    local input=$1 dest=$2 frame=$3
    shift 3
    game --user "$tmp/run" --no-sram --load-state "$input" --headless "$((frame+1))" \
        --save-state "$frame:$tmp/$dest.state" "$@"
}
cards() {
    scene "$1" editor 190 --click 10:109,105
    scene "$tmp/editor.state" unit 93 --click 10:71,117
    scene "$tmp/unit.state" status 142 --click 10:30,115,h --click 30:30,115
}
cards "$states/10999.state"
scene "$tmp/status.state" member 66 --click 10:24,58,h
scene "$tmp/unit.state" lord 150 --click 10:30,56,h --click 30:30,56
scene "$states/12200.state" squad 100 --click 10:126,108 --click 60:118,120
scene "$tmp/squad.state" info 80 --click 10:136,84
scene "$tmp/squad.state" info1 80 --click 10:104,66
scene "$states/12200.state" deploy 1380 --click 10:128,100,r --click 100:86,118,h --click 130:86,118 \
    --click 300:110,28 --click 500:128,100 --click 700:64,175 --click 980:112,86 --click 1260:200,200,r
scene "$tmp/deploy.state" squad2 60 --click 4:112,95
scene "$tmp/status.state" top 66 --click 10:56,46,h
scene "$tmp/squad2.state" squad2hover 40 --click 4:99,39,h
scene "$tmp/squad2.state" cycle2 40 --click 4:99,39
scene "$tmp/squad2.state" member2 40 --click 4:104,66,h
scene "$tmp/squad.state" fixedheader 40 --click 4:99,39,h
scene "$states/4350.state" yes 169 --click 10:52,92 --click 40:192,139
echo '3 16 LEFT' >"$tmp/left.txt"
echo '3 16 A' >"$tmp/confirm.txt"
scene "$tmp/info1.state" abilities 65 --script "$tmp/left.txt"
scene "$tmp/cycle2.state" terrain 65 --script "$tmp/confirm.txt"
run() {
    SCENE=8 CASE=$1 PROFILE=$2 "$tmp/hd23" --data "$install" --user "$tmp/test" --"$font" \
        --no-sram --no-mods --load-state "${3:-$tmp}/$1.state"
}
for font in hd-font no-hd-font; do
    echo "Testing --$font"
    for p in 0 1 2 3 4 5 6; do run status "$p"; done
    unset HD23_PREVIEW
    for p in 1 4 5; do
        run 4350 "$p" "$states"
        run yes "$p"
    done
    for card in member top lord info info1 abilities squad squad2 squad2hover fixedheader member2 cycle2 terrain; do
        run "$card" 1
    done
done
