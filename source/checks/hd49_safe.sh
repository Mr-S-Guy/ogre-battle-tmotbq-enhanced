#!/bin/bash
# bash checks/hd49_safe.sh SOURCE NATIVE_BUILD INSTALL FIELD_STATE
# Needs SDL 2.24 and GNU ld --wrap. Isolated test profiles only.
set -eu
ulimit -c 0
s=$(realpath "$1")
b=$(realpath "$2")
g=$(realpath "$3")
state=$(realpath "$4")
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
export SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=dummy
wrap=()
for name in frontend_run SDL_Init SDL_InitSubSystem SDL_CreateWindow SDL_CreateRenderer SDL_CreateTexture \
     SDL_UpdateTexture SDL_GetKeyboardFocus SDL_GetMouseFocus SDL_ShowSimpleMessageBox SDL_RenderPresent \
     apu_playback sram_save sram_backup_failed;do wrap+=("-Wl,--wrap=$name");done
cc -O1 -Wall -Wextra -I"$s/src" -I"$s/src/core" $(sdl2-config --cflags) "$s/checks/hd49_safe.c" \
    "$b"/CMakeFiles/ogre.dir/src/platform/*.o "$b"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm "${wrap[@]}" -o "$d/check"
cd "$d"
cat >original <<'CONFIG'
music=33
effects=47
map=3
combat=2
widescreen=1
mouse_lock=0
show_map_days=1
window_width=960
window_height=540
CONFIG
seed() {
    folder="$d/profile $1"
    mkdir -p "$folder"
    cp original "$folder/hd-settings.ini"
    echo "hd_font = 1" >"$folder/ogre.ini"
    log="$folder/hd-session.log"
}
fail() {
    echo "FAILED $mode"
    cat result
    if [[ -f $log ]];then cat "$log";fi
    exit 1
}
run() {
    local rc=0
    mode=$1
    want=$2
    shift 2
    HD49_CASE="$mode" ./check --data "$g" --user "$folder" --load-state "$state" --no-sram "$@" >result 2>&1 || rc=$?
    [[ $rc == "$want" ]] || fail
    if [[ $want == 0 ]];then
        grep -q "Played 4 frames" result || fail
        grep -q 'Hardware check passed' "$log" || fail
        grep -q 'END status=0' "$log" || fail
        if [[ $mode != links ]];then grep -q 'HD50d / 1.0.2' "$folder/hd-audio.log" || fail;fi
    else
        grep -q "Message error" result || fail
    fi
}
seed modes
run ordinary 0
grep -q 'First launch' "$log"
grep -q 'First rate=3 music=33 effects=47' result || fail
test -s "$folder/hd-launch.ok"
cp "$folder/hd-settings.ini" previous
run safe-field 0 --hd-font --safe-mode --scale 7
cmp previous "$folder/hd-settings.ini"
grep -q 'safe=1 reset=0 first=0 mods_enabled=0' "$log"
grep -q 'last_scale=0' "$folder/hd-audio.log"
run ordinary 0
grep -q 'First rate=3 music=33 effects=47' result || fail
echo 'PASS safe mode is temporary. Software requested, 512 x 448, original font, original width and both sounds at 100%. F8 and 4 still work. Normal launch restores player choices.'
echo "preserve me" >sentinel
ln -s "$d/sentinel" "$folder/hd-settings.ini.tmp.0"
run reset 0 --reset-settings
grep -q 'preserve me' sentinel
for pair in map=1 combat=1 fullscreen=0 widescreen=1 mouse_lock=1 show_map_days=0 music=100 effects=100;do
    grep -qx "$pair" "$folder/hd-settings.ini" || fail
done
cp "$folder/hd-settings.ini" current
run fresh 0
grep -q 'First rate=1 music=100 effects=100' result || fail
cmp current "$folder/hd-settings.ini"
grep -q 'hd_font = 1' "$folder/ogre.ini"
echo 'PASS permanent reset survived restart, retained an unrelated temporary link and the independent font setting.'
seed malformed
printf '\xff\x00fullscreen=1\nwindow_width=INVALID\n' >"$folder/hd-settings.ini"
cp "$folder/hd-settings.ini" bad
run malformed 0 --safe-mode
cmp bad "$folder/hd-settings.ini"
rm "$folder/hd-settings.ini"
cp original "$folder/hd30.ini"
run legacy 0 --safe-mode
test ! -e "$folder/hd-settings.ini"
cmp original "$folder/hd30.ini"
mkdir "$folder/hd-settings.ini"
run blocked 0 --safe-mode
test -d "$folder/hd-settings.ini"
echo 'PASS safe mode leaves malformed, legacy and inaccessible settings untouched.'
seed blocked-reset
for i in {0..15};do touch "$folder/hd-settings.ini.tmp.$i";done
run blocked-reset 1 --reset-settings
cmp original "$folder/hd-settings.ini"
test ! -e "$folder/hd-launch.ok"
echo 'PASS failure creating reset file is visible and preserves old preferences.'
for mode in silent controller pad fallback texture-retry upload-retry small backup;do
    seed "$mode"
    # With a wide, text-free map the game skips HD uploads on purpose.
    if [[ $mode == small ]];then echo widescreen=0 >>"$folder/hd-settings.ini";fi
    run "$mode" 0
    case "$mode" in
      silent) grep -q 'Audio unavailable' "$log" || fail;;
      controller) grep -q 'Controller detection unavailable' "$log" || fail;;
      pad) grep -q 'Gamepads opened 1' "$log" || fail; if grep -q 'Test profile' "$log";then fail;fi;;
      small) grep -q 'Reduced font scale' "$log" || fail; grep -q 'last_scale=1' "$folder/hd-audio.log" || fail;;
      backup) grep -q 'Message warning.*backup failed' result || fail;;
    esac
    echo "PASS $mode recovery"
done
seed links
ln -s "$d/sentinel" "$folder/hd-audio.log"
ln -s "$d/sentinel" "$folder/ogre_shot_000000.png"
run links 0
grep -qx "preserve me" sentinel
echo 'PASS diagnostic and screenshot paths ignored redirected files.'
for mode in video window renderer texture save conflict;do
    seed "$mode"
    if [[ $mode == conflict ]];then run "$mode" 1 --reset-settings --safe-mode;else run "$mode" 1;fi
    if [[ $mode != save ]];then test ! -e "$folder/hd-launch.ok";fi
    echo "PASS $mode visible error"
done
