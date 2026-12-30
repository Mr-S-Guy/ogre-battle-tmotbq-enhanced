#!/bin/bash
# bash checks/hd40_devices.sh SOURCE NATIVE_BUILD INSTALL FIELD_STATE
# Use a disposable copy of a battlefield checkpoint, e.g. field_00.state
# from hd38_campaign.sh. SDL >= 2.24 and GNU ld --wrap are required.
set -eu
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
state=$(realpath "$4")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
wrap=()
for x in SDL_CreateRenderer SDL_GetMouseFocus SDL_GetKeyboardFocus SDL_RenderPresent SDL_SetWindowFullscreen \
  run_frame state_save state_load write_png history_save history_load SDL_OpenAudioDevice SDL_PauseAudioDevice \
  SDL_CloseAudioDevice SDL_LockAudioDevice SDL_UnlockAudioDevice SDL_GetTicks SDL_GetPerformanceCounter \
  SDL_GetPerformanceFrequency SDL_Delay output_queue SDL_CreateTexture SDL_DestroyTexture SDL_RenderCopy SDL_RenderCopyEx \
  SDL_GetKeyboardState SDL_GameControllerOpen SDL_GameControllerClose SDL_Quit;do
  wrap+=("-Wl,--wrap=$x")
done
cc ${HD41_DEEP:+-DHD41_DEEP -DHD40_LONG_BURSTS} ${HD40_LONG_BURSTS:+-DHD40_LONG_BURSTS} -O1 -Wall -Wno-unused-function -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd40_devices.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm "${wrap[@]}" ${HD40_LDFLAGS:-} -o "$tmp/check"
cd "$tmp"
for font in ${FONTS:-no-hd-font hd-font};do
    for mode in ${CASES:-40 41 42 43 44 45 46 47};do
        case "$mode" in
          40) n=2500 ;;
          41) n=5000 ;;
          42|43) n=100 ;;
          *) n=1 ;;
        esac
        echo "CASE $mode $font"
        user="$tmp/$mode-$font"
        SCENE=$mode PROFILE=0 ROUNDS="${COUNT:-$n}" ./check --"$font" --no-sram --no-mods --user "$user" \
           --data "$game" --load-state "$state" 2>diagnostics || { tail -15 diagnostics;exit 1; }
        grep -q 'device_underruns=0 missing_frames=0 ' "$user/hd-audio.log"
        grep -q 'skipped_presentations=0 ' "$user/hd-audio.log"
        grep -q 'queue_errors=0 queue_full=0' "$user/hd-audio.log"
        grep -E 'active_presentations=|device_underruns=' "$user/hd-audio.log"
    done
done
