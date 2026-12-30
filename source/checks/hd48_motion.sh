#!/bin/bash
# Linux. Use local states made by hd38_campaign, hd46_endings and
# checkpoints from the manual / test recordings. Each extra list row
# is an absolute, space-free file path, short label, window count,
# input mode (0 idle, 2 pan, 3 arrows, 4 confirm) and 0.
set -euo pipefail
src=$(realpath "$1"); build=$(realpath "$2"); game=$(realpath "$3")
export STAGES=$(realpath "$4")
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
if [[ -n ${SAVE_COMPARISON:-} ]];then printf "%s\n" "$tmp" >"$SAVE_COMPARISON";fi
if [[ -z ${SAVE_COMPARISON:-} ]];then trap 'rm -rf "$tmp"' EXIT;fi
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
ulimit -c 0
compile() {
    cc -O2 -Wall -Wno-unused-function -DREFERENCE="$1" -I"$2/src" -I"$2/src/core" $(sdl2-config --cflags) "$here/$4.c" \
        "$3"/CMakeFiles/ogre.dir/src/platform/*.o "$3"/libogre_{engine,res}.a \
        $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/$4-$1"
}
run() {
    (cd "$tmp"; "./$1" --data "$game" --user "$tmp/user-$1" --no-sram --no-mods --headless 1 --load-state "$STAGES/field_00.state")
}
if [[ $5 = frozen ]];then
    compile 0 "$src" "$build" hd48_motion_frozen
    run hd48_motion_frozen-0
    exit
fi
if [[ $5 = camera ]];then
    compile 0 "$src" "$build" hd48_camera
    run hd48_camera-0
    exit
fi
old=$(realpath "$5"); oldbuild=$(realpath "$6")
end=$(realpath "$7")
{
    for i in {00..28}; do
        for hour in 5 17;do echo "$STAGES/field_$i.state field-$i-$hour 60 1 $hour";done
        echo "$STAGES/combat_$i.state combat-$i 48 4 0"
        if [[ $i != 24 ]];then
            echo "$STAGES/world_$i.state world-$i 36 2 0"
            echo "$STAGES/save_$i.state save-$i 30 3 0"
        fi
    done
    for i in {00..12};do
        echo "$end/castle$i.state castle-$i 42 5 0"
        echo "$end/credits$i.state credits-$i 42 5 0"
    done
    cat "$8"
} >"$tmp/manifest"
for prev in 1 0;do
    if ((prev)); then compile 1 "$old" "$oldbuild" hd48_motion
    else compile 0 "$src" "$build" hd48_motion;fi
    run hd48_motion-$prev <"$tmp/manifest"
done
