#!/bin/bash
# bash checks/hd48_input.sh SOURCE BUILD GAME STATE_DIRECTORY [trace|focus|drop|both]
# STATE_DIRECTORY holds the HD30 field (12200.state) and combat (74600.state).
# Runs use private user folders and no local mods. Linux, SDL 2.24+, GNU ld.
set -euo pipefail
ulimit -c 0
src=$(realpath "$1");build=$(realpath "$2");game=$(realpath "$3");states=$(realpath "$4")
which_test=${5:-both}
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
wrap=()
for x in SDL_CreateRenderer SDL_GetMouseFocus SDL_GetKeyboardFocus SDL_RenderPresent SDL_SetWindowFullscreen \
  run_frame state_save state_load write_png history_save history_load SDL_OpenAudioDevice SDL_PauseAudioDevice \
  SDL_CloseAudioDevice SDL_LockAudioDevice SDL_UnlockAudioDevice SDL_GetTicks SDL_GetPerformanceCounter \
  SDL_GetPerformanceFrequency SDL_Delay output_queue SDL_CreateTexture SDL_DestroyTexture SDL_RenderCopy SDL_RenderCopyEx \
  SDL_GetKeyboardState SDL_GameControllerOpen SDL_GameControllerClose SDL_Quit pace_batch SDL_PollEvent;do
  wrap+=("-Wl,--wrap=$x")
done
sed -e 's/^void __wrap_run_frame(/void hd40_frame(/' \
    -e 's/^void __wrap_SDL_RenderPresent(/void hd40_present(/' \
    -e 's/^int __wrap_output_queue(/int hd40_queue(/' \
    "$src/checks/hd40_devices.c" >"$temp/hd48_devices.inc"
cc -I"$temp" -O1 -Wall -Wno-unused-function -I"$src/src" -I"$src/src/core" -I"$src/checks" $(sdl2-config --cflags) \
    "$src/checks/hd48_input.c" "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm "${wrap[@]}" -o "$temp/check"
cd "$temp"
run_test() {
    user=$temp/$SCENE-$state-$font-$PROFILE-$SEED
    ./check --"$font" --no-sram --no-mods --user "$user" --data "$game" --load-state "$states/$state.state" \
        > output 2>error || { echo "Failed $SCENE $state $font $PROFILE $SEED";tail -10 error;exit 1; }
    grep -q 'device_underruns=0 missing_frames=0 ' "$user/hd-audio.log"
    grep -q 'skipped_presentations=0 ' "$user/hd-audio.log"
    grep -q 'queue_errors=0 queue_full=0' "$user/hd-audio.log"
    grep -q '^PASS balanced' output
    grep -E '^PASS (trace|focus|drop)' output | sed "s/^PASS /PASS state=$state font=$font /"
}
export SCENE SEED PROFILE ROUNDS=24
if [[ $which_test = trace || $which_test = both ]];then
    SCENE=48
    for state in ${CASES_48:-12200 74600}; do
        for PROFILE in ${PADS_48:-0 1 2 3 4 5 6};do
            for n in ${SEEDS_48:-1 2 3};do
                SEED=$((state+PROFILE*151+n*727))
                for font in hd-font no-hd-font;do run_test;done
            done
        done
    done
fi
if [[ $which_test = focus || $which_test = both ]];then
    SCENE=49 SEED=1
    for state in ${CASES_48:-12200 74600};do
        for PROFILE in ${PADS_48:-0 1 2 3 4 5 6};do
            for font in hd-font no-hd-font;do run_test;done
        done
    done
fi
if [[ $which_test = drop || $which_test = both ]];then
    SCENE=50 SEED=1
    for state in ${CASES_48:-12200 74600};do
        for PROFILE in ${PADS_48:-0 1 2 3 4 5 6};do
            font=hd-font
            run_test
        done
    done
fi
