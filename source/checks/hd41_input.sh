#!/bin/bash
# bash hd41_input.sh SOURCE NATIVE_BUILD INSTALL STATE_FOLDER [TRACE_DIRECTORY]
# STATE_FOLDER holds 12200.state and 74600.state (map and combat).
# Run on Linux with SDL2 dummy drivers, GNU ld and assertion-enabled tests.
set -euo pipefail
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
states=$(realpath "$4")
checks=$(cd "$(dirname "$0")" && pwd)
out=''
if [[ -n ${5:-} ]];then mkdir -p "$5";out=$(realpath "$5");fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
wrap=()
for x in SDL_CreateRenderer SDL_GetMouseFocus SDL_GetKeyboardFocus SDL_RenderPresent SDL_SetWindowFullscreen \
  run_frame state_save state_load write_png history_save history_load SDL_OpenAudioDevice SDL_PauseAudioDevice \
  SDL_CloseAudioDevice SDL_LockAudioDevice SDL_UnlockAudioDevice SDL_GetTicks SDL_GetPerformanceCounter \
  SDL_GetPerformanceFrequency SDL_Delay output_queue SDL_CreateTexture SDL_DestroyTexture SDL_RenderCopy SDL_RenderCopyEx \
  SDL_GetKeyboardState SDL_GameControllerOpen SDL_GameControllerClose SDL_Quit pace_batch SDL_PollEvent apu_reserve;do
  wrap+=("-Wl,--wrap=$x")
done
# Use the existing test harness for SDL devices and controlled time.
# Override three hooks to record input timing and collect all failed cases.
sed -e 's/^void __wrap_run_frame(/void hd40_frame(/' \
    -e 's/^void __wrap_SDL_RenderPresent(/void hd40_present(/' \
    -e 's/^void __wrap_SDL_CloseAudioDevice(/void hd40_close(/' \
    "$src/checks/hd40_devices.c" >"$tmp/hd41_devices.inc"
cc -I"$tmp" -O1 -Wall -Wno-unused-function -I"$src/src" -I"$src/src/core" -I"$src/checks" $(sdl2-config --cflags) "$checks/hd41_input.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm "${wrap[@]}" ${HD41_LDFLAGS:-} -o "$tmp/check"
cd "$tmp"
failed=0
for state in ${STATES:-12200 74600};do
    for font in ${FONTS:-hd-font no-hd-font};do
        echo "CASE $state $font"
        user="$tmp/$state-$font"
        SCENE=48 PROFILE=0 ./check --"$font" --no-sram --no-mods --user "$user" \
           --data "$game" --load-state "$states/$state.state" > output 2>diagnostics || { tail -10 output;head -8 diagnostics;tail -4 diagnostics;exit 1; }
        if ! grep -q 'device_underruns=0 missing_frames=0 ' "$user/hd-audio.log";then
            echo 'FAIL audio delivery'
            grep 'underrun at' diagnostics || true
            failed=1
        fi
        if [[ -n ${HD41_TRACE:-} ]];then grep -E '^(RESERVE|DRAW)' output;fi
        grep -q 'skipped_presentations=0 ' "$user/hd-audio.log"
        grep -q 'queue_errors=0 queue_full=0' "$user/hd-audio.log"
        grep -q 'active_presentations=161 queued_blocks=161' "$user/hd-audio.log"
        grep -q 'PASS markers=160' output
        grep -E '^(PASS|OBS)' output
        grep -E 'active_presentations=|device_underruns=|skipped_presentations=' "$user/hd-audio.log"
        if [[ -n $out ]];then grep -E '^(TRACE|PASS|CPU)' output >"$out/$state-$font.txt";fi
    done
done
exit "$failed"
