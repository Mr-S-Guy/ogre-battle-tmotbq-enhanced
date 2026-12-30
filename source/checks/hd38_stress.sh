#!/bin/bash
# Linux, SDL 2.24+ development package and a native CMake build. Supply
# source, build, game root and optionally a directory with untouched
# army_route checkpoints from frames 10999 and 12200.
set -eu
ulimit -c 0
src=$1
build=$2
game=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd38_stress.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm \
    -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_SetWindowFullscreen,--wrap=run_frame,--wrap=apu_playback,--wrap=SDL_OpenAudioDevice,--wrap=state_save,--wrap=state_load,--wrap=write_png,--wrap=history_save,--wrap=history_load,--wrap=headless_run,--wrap=rename \
    -o "$tmp/check"
states=${4:-$tmp}
if [ "$states" = "$tmp" ];then
    args=()
    while read -r click;do
        if [ "${click%%:*}" -lt 12200 ];then args+=(--click "$click");fi
    done < <(PYTHONPATH="$src/tools" python3 -c 'import army_route as a; print(*a.start_clicks(),sep="\n")')
    for f in 10999 12200;do args+=(--save-state "$f:$tmp/$f.state");done
    "$build/ogre" --headless 12201 --data "$game" --user "$tmp/start" --no-mods --no-sram "${args[@]}"
fi
base=("$tmp/check" --data "$game" --no-mods --no-sram)
for p in 0 1 2 3 4 5 6; do
    SCENE=20 PROFILE=$p "${base[@]}" --hd-font --user "$tmp/p$p" --load-state "$states/12200.state"
done
SCENE=21 PROFILE=1 "${base[@]}" --no-hd-font --user "$tmp/slider" --load-state "$states/12200.state"
"${base[@]}" --hd-font --user "$tmp/hist" --headless 1 --load-state "$states/10999.state"

# Optional fifth and sixth arguments are an HD37 source and build directory.
# Use "" as the fourth argument to generate both checkpoints automatically.
if [ "$#" -ge 6 ]; then
    set -o pipefail
    for v in 37 38; do
        code=$src
        obj=$build
        if [ "$v" = 37 ]; then code=$5;obj=$6;fi
        cc -O2 -I"$code/src" -I"$code/src/core" $(sdl2-config --cflags) \
            "$src"/checks/hd38_stress_compat.c "$obj"/CMakeFiles/ogre.dir/src/platform/*.o \
            "$obj"/libogre_{engine,res}.a $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/compat$v"
    done
    for writer in 37 38; do
        reader=$((75-writer))
        for state in 10999 12200; do
            for mask in 0 1 2 3; do
                export OGRE_TEST_MASK=$mask
                dir="$tmp/$writer-$state-$mask"
                mkdir "$dir"
                opts=(--no-mods --no-sram --headless 1 --data "$game" --user "$dir" --load-state "$states/$state.state")
                OGRE_TEST_WRITE=1 "$tmp/compat$writer" "${opts[@]}" | grep '^FRAME ' > "$tmp/write"
                OGRE_TEST_WRITE=0 "$tmp/compat$reader" "${opts[@]}" | grep '^FRAME ' > "$tmp/read"
                diff -u "$tmp/write" "$tmp/read"
                printf "PASS HD%s to HD%s. Snapshot %s. Hint %d. Nickname %d. 48 matching frames.\n" "$writer" "$reader" "$state" "$((mask&1))" "$((mask>>1))"
            done
        done
    done
fi
