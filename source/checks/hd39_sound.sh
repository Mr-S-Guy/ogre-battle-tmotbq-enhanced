#!/bin/bash
# Linux offline checks using locally generated test states. For field and
# combat, give the directory containing the HD30 12200 and 74600 states.
# For stage transitions use the directory produced by hd38_campaign.sh.
set -eu
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
mode=${4:-all}
states=${5:-}
series=${6:-}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
compile_sound_check() {
    local name="$1"
    shift
    cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd39_sound_$name.c" \
      "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm "$@" -o "$tmp/$name"
}
args=(--data "$game" --no-mods --no-sram)
case "$mode" in
    all|release|sink|transitions) ;;
    *) echo "Choose all, release, sink or transitions" >&2;exit 2 ;;
esac
if [ "$mode" = all ] || [ "$mode" = release ];then
    compile_sound_check release -Wl,--wrap=headless_run
    HD39_SOUND_TEMP="$tmp/isolated" "$tmp/release" "${args[@]}" --headless 1 --user "$tmp/isolated"
fi
if [ "$mode" = all ] || [ "$mode" = sink ];then
    if [ -z "$states" ];then
        states="$tmp"
        clicks=()
        while read -r press;do clicks+=(--click "$press");done < <(PYTHONPATH="$src/tools" python3 -c 'import stage_route;print(*stage_route.hd_tutorial(),sep="\n")')
        "$build/ogre" "${args[@]}" --headless 74601 --user "$tmp/open" --save-state "12200:$tmp/12200.state" \
          --save-state "74600:$tmp/74600.state" "${clicks[@]}"
    fi
    wrap=()
    for x in SDL_OpenAudioDevice SDL_LockAudioDevice SDL_UnlockAudioDevice SDL_PauseAudioDevice \
      SDL_ClearQueuedAudio SDL_GetQueuedAudioSize SDL_QueueAudio SDL_CloseAudioDevice \
      SDL_GetPerformanceCounter SDL_GetPerformanceFrequency SDL_Delay SDL_GetMouseFocus \
      SDL_GetKeyboardFocus SDL_CreateRenderer pace_batch run_frame output_queue SDL_RenderPresent;do
        wrap+=("-Wl,--wrap=$x")
    done
    compile_sound_check sink "${wrap[@]}"
    for file in 12200 74600;do
        for font in no-hd-font hd-font;do
            echo "SINK $file $font"
            "$tmp/sink" "${args[@]}" --load-state "$states/$file.state" --user "$tmp/$file-$font" --"$font"
        done
    done
fi
if [ "$mode" = all ] || [ "$mode" = transitions ];then
    : "${series:?supply the hd38_campaign checkpoint directory as argument six}"
    export CHECKPOINTS=$(realpath "$series")
    compile_sound_check transitions -Wl,--wrap=headless_run
    cd "$tmp"
    ./transitions "${args[@]}" --headless 1 --user "$tmp/probe"
fi
