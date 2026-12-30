#!/bin/bash
# Linux, SDL 2.24+ headers and runtime. Use temporary states only.
set -eu
src=$1
build=$2
install=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd22.c" \
   "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
   "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
   -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_SetWindowFullscreen,--wrap=run_frame,--wrap=history_save,--wrap=state_save,--wrap=state_load,--wrap=write_png \
   -o "$tmp/hd22"

cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd22-save.c" \
   "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
   "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
   -Wl,--wrap=headless_run \
   -o "$tmp/hd22-save"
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
scene "$tmp/squad2.state" cost 40 --click 4:99,39
run() {
    SCENE=$1 PROFILE=$2 "$tmp/hd22" --data "$install" --user "$tmp/test" --"$font" \
        --no-sram --no-mods --load-state "${4:-$tmp}/$3.state"
}
for font in hd-font no-hd-font; do
    echo "Testing --$font"
    run 11 1 4350 "$states"
    run 10 1 status
    run 10 4 member
    run 10 4 info1
    run 10 5 squad2
    run 13 1 lord
    run 13 4 info
    run 13 5 squad
    run 12 1 cost
done
NAMED_STATE="$tmp/named.state" "$tmp/hd22-save" --data "$install" --user "$tmp/test" \
    --no-sram --no-mods --load-state "$states/10999.state" --headless 1
save_first() {
    game --user "$tmp/$1" --headless 550 --load-state "$2" \
        --click 100:127,105,h --click 130:143,105,h --click 160:143,105 \
        --click 250:119,103,h --click 260:119,103 --click 400:128,104,h --click 410:128,104
}
save_first plain "$states/10999.state"
save_first renamed "$tmp/named.state"
cmp "$tmp/plain/ogre.srm" "$tmp/renamed/ogre.srm"
test ! -e "$tmp/plain/ogre.srm.names" && test -s "$tmp/renamed/ogre.srm.names"
echo 'PASS identical save bytes with and without the separate name file.'
game --user "$tmp/renamed" --headless 2201 --click 200:128,100 --click 500:128,100 \
    --click 1300:170,127 --click 1750:128,131,h --click 1800:128,131 --save-state "2200:$tmp/continued.state"
cards "$tmp/continued.state"
CONTINUED=1 "$tmp/hd22-save" --data "$install" --user "$tmp/renamed" --no-mods \
    --load-state "$tmp/status.state" --headless 1
