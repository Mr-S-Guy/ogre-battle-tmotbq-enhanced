#!/usr/bin/env bash
# Linux SDL2 with a dummy display. Args: source build local-game fixtures
# plus one file for each other scene. See Technical/BUILD.txt.
set -euo pipefail
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
seq=$(realpath "$4")
here=$(cd "$(dirname "$0")" && pwd)
temp=$(mktemp -d)
if [[ -n ${KEEP_FOR_DEBUG:-} ]];then echo "$temp" > "$KEEP_FOR_DEBUG";fi
if [[ -z ${KEEP_FOR_DEBUG:-} ]];then trap 'rm -rf "$temp"' EXIT;fi
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
unset SIDE PICTURES
common=(--data "$game" --no-mods --no-sram)
compile_test(){
    cc -O1 -DTEST_REPAINT -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$here/$1.c" \
      "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
      $(sdl2-config --libs) -lm "-Wl,$2" -o "$temp/$1"
}
compile_test check_map --wrap=headless_run
compile_test toggle --wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_UpdateTexture,--wrap=run_frame,--wrap=ui_mouse_click
for state in "$seq"/{world,field}_*.state;do echo "$state" "$(basename "$state")" 4;done >"$temp/maps"
"$temp/check_map" "${common[@]}" --user "$temp/map-user" --headless 1 <"$temp/maps" >"$temp/out"
echo "PASS $(wc -l <"$temp/out") frozen map presentations and serialized PPU checks."
names=(Field World Edit Combat Intro Ending Credits Title Cards Quest Name)
state_files=("$seq/field_07.state" "$seq/world_28.state" "${@:5}")
(( ${#state_files[@]}==${#names[@]} ))
export SCENES="${names[*]}"
export GUIDES='0 1'
run_scene(){
    local u
    u=$(mktemp -d "$temp/profile.XXXXXX")
    timeout 150 "$temp/toggle" "${common[@]}" --user "$u" --load-state "$1" --hd-font 2>"$2"
}
for index in "${!names[@]}";do
    export NAME=${names[$index]} WARM=3
    if [[ $NAME == Combat ]];then WARM=35;fi
    for CONTROL in 0 1;do for SPACE in 0 1;do
        export CONTROL SPACE
        run_scene "${state_files[$index]}" "$temp/$NAME-$CONTROL-$SPACE.log"
    done;done
done
python3 "$here/verify_toggles.py" "$temp"
echo "PASS ${names[*]}."
export SIDE=1 CONTROL=0 WARM=3
for index in 0 1 2;do
    export NAME=${names[$index]}
    for SPACE in 0 1;do
        export SPACE
        run_scene "${state_files[$index]}" "$temp/side.log"
        awk '$1=="T" && $5==18 {print $2,$4,$21,$22,$23; if($21==1 && $22==($4?-49:305) && $23==96)ok++} END{exit ok!=1}' "$temp/side.log"
    done
done
echo "PASS six margin clicks across battlefield, world and Edit Units."
