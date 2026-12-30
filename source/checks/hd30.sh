#!/bin/bash
# Build with OGRE_RECOMP=OFF first. Inputs are local. Never touches real saves.
set -eu
src=$1
build=$2
game=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
states=${HD30_TEST_STATES:-$tmp}
if [ "$states" = "$tmp" ]; then
    args=()
    while read -r click;do args+=(--click "$click");done < <(PYTHONPATH="$src/tools" python3 -c 'import stage_route; print(*stage_route.hd_tutorial(),sep="\n")')
    for f in 12200 15600 74600 75200;do args+=(--save-state "$f:$tmp/$f.state");done
    "$build/ogre" --headless 75201 --data "$game" --user "$tmp/initial" --no-mods --no-sram "${args[@]}"
fi
python3 "$src/checks/hd30_rules.py" "$build/ogre" "$game" "$states/15600.state"
for check in hd30 hd30_audio;do
    flags="-Wl,--wrap=headless_run"
    if [ "$check" = hd30 ];then
        flags="-Wl,--wrap=SDL_OpenAudioDevice,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_SetWindowFullscreen,--wrap=run_frame,--wrap=state_save,--wrap=state_load,--wrap=write_png"
    fi
    cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/$check.c" \
      "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
      "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm "$flags" -o "$tmp/$check"
done
base=(--data "$game" --no-sram --no-mods)
for p in 1 4 5; do
    for scene in 5 8; do
        PROFILE=$p SCENE=$scene "$tmp/hd30" "${base[@]}" --user "$tmp/$p-$scene" --load-state "$states/12200.state" --hd-font
    done
done
MOUSE=1 PROFILE=1 SCENE=5 "$tmp/hd30" "${base[@]}" --user "$tmp/mouse" --load-state "$states/12200.state" --hd-font
FIGHT=1 PROFILE=1 SCENE=8 "$tmp/hd30" "${base[@]}" --user "$tmp/fight" --load-state "$states/75200.state" --hd-font
SCENE_STATE="$states/15600.state" "$tmp/hd30_audio" "${base[@]}" --user "$tmp/mixer" --headless 1
SCENE_STATE="$states/74600.state" FIGHT=1 "$tmp/hd30_audio" "${base[@]}" --user "$tmp/mixer2" --headless 1
