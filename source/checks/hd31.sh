#!/bin/bash
# Linux, SDL 2.24+ headers and runtime. Use temporary states only.
set -eu
src=$1
build=$2
install=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd31.c" \
   "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
   "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
   -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_LockTexture,--wrap=SDL_UnlockTexture,--wrap=SDL_SetWindowFullscreen,--wrap=run_frame,--wrap=apu_playback,--wrap=SDL_OpenAudioDevice,--wrap=state_save,--wrap=state_load,--wrap=write_png \
   -o "$tmp/hd31"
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
run() {
    SCENE=$1 PROFILE=$2 "$tmp/hd31" --data "$install" --user "$3" --hd-font --no-sram --no-mods --load-state "$4.state"
}
mkdir -p "$tmp/prefs"
printf 'music=71\neffects=54\nmap=3\ncombat=4\n' > "$tmp/prefs/hd30.ini"
cp "$tmp/prefs/hd30.ini" "$tmp/original"
for i in 10 11 12; do run "$i" 1 "$tmp/prefs" "$states/12200";done
cmp "$tmp/original" "$tmp/prefs/hd30.ini"
for i in 0 1 2 3 4 5 6; do run 5 "$i" "$tmp/key$i" "$states/12200";done
for i in 1 4 5; do
    run 6 "$i" "$tmp/rename$i" "$tmp/member"
    run 7 "$i" "$tmp/help$i" "$states/12200"
    run 8 "$i" "$tmp/continue$i" "$tmp/saved"
    run 9 "$i" "$tmp/title$i" "$tmp/empty"
done
