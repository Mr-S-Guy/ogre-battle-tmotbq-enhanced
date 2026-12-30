#!/bin/bash
# Usage: bash checks/hd35_pointer.sh SOURCE BUILD INSTALL
set -eu
src=$1 build=$2 game=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
states=${HD30_TEST_STATES:-$tmp}
if [ "$states" = "$tmp" ]; then
    args=()
    while read -r click;do args+=(--click "$click");done < <(PYTHONPATH="$src/tools" python3 -c 'import stage_route; print(*stage_route.hd_tutorial(),sep="\n")')
    for f in 11100 12200 15600 74600;do args+=(--save-state "$f:$tmp/$f.state");done
    "$build/ogre" --headless 74601 --data "$game" --user "$tmp/initial" --no-mods --no-sram "${args[@]}"
fi
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd35_pointer.c" \
   "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
   -Wl,--wrap=SDL_OpenAudioDevice,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_SetWindowFullscreen,--wrap=run_frame,--wrap=state_save,--wrap=state_load,--wrap=write_png,--wrap=SDL_GetKeyboardState \
   -o "$tmp/check"
advance(){ "$build/ogre" --data "$game" --user "$tmp/start" --no-sram --no-mods --no-hd-font --headless "$1" --load-state "$2" --save-state "$(($1-1)):$tmp/$3.state" "${@:4}"; }
advance 145 "$states/74600.state" bar --script <(echo '2 8 A')
if [ -n "${TARGET_STATE:-}" ];then
    cp "$TARGET_STATE" "$tmp/target.state"
else
    base=${HD17_TEST_STATES:-$tmp}
    if [ "$base" = "$tmp" ]; then
        args=()
        while read -r click; do if [ "${click%%:*}" -lt 12200 ];then args+=(--click "$click");fi
        done < <(PYTHONPATH="$src/tools" python3 -c 'import army_route as a; print(*a.start_clicks(),sep="\n")')
        "$build/ogre" --data "$game" --user "$tmp/start" --no-sram --no-mods --headless 12201 --save-state "12200:$tmp/field.state" "${args[@]}"
        field="$tmp/field.state"
    else field="$base/12200.state";fi
    advance 106 "$field" unit --click 10:126,108 --click 60:118,120
    advance 90 "$tmp/unit.state" move --script <(echo '5 8 A')
    advance 90 "$tmp/move.state" target --script <(echo '5 8 A')
fi
inputs=("$states/15600" "$tmp/target" "$states/11100" "$states/12200" "$tmp/bar" "$tmp/target" "$states/15600")
names=('sword' 'order target' 'world hand' 'unit icons' 'combat commands' 'variable right stick' 'edge scroll')
profiles=(1 4 5 1 4 5 1)
for POINTER in ${CASES:-0 1 2 3 4 5 6};do
  for RATE in 1 2 3 4;do
    user="$tmp/p$POINTER-$RATE"
    mkdir -p "$user"
    printf 'map=%s\ncombat=%s\n' "$RATE" "$RATE" >"$user/hd-settings.ini"
    SCENE=${VIEW:-5} PROFILE=${profiles[$POINTER]} POINTER=$POINTER RATE=$RATE \
      "$tmp/check" --data "$game" --no-sram --no-mods --hd-font --user "$user" --load-state "${inputs[$POINTER]}.state" >"$user/log"
    if (( POINTER<3 ));then
        test "$(wc -l <"$user/log")" -eq 54
        diff -u "$tmp/p$POINTER-1/log" "$user/log"
    elif (( POINTER<5 ));then
        test "$(wc -l <"$user/log")" -ge 6
    fi
    echo "PASS ${names[$POINTER]} ${RATE}x view ${VIEW:-5}, SDL virtual controller, movement and simulation cadence."
  done
  if (( POINTER<3 ));then
      user="$tmp/p$POINTER-change"
      SCENE=${VIEW:-5} PROFILE=${profiles[$POINTER]} POINTER=$POINTER RATE=1 CHANGE_RATE=1 \
        "$tmp/check" --data "$game" --no-sram --no-mods --hd-font --user "$user" --load-state "${inputs[$POINTER]}.state" >"$tmp/change"
      diff -u "$tmp/p$POINTER-1/log" "$tmp/change"
      echo "PASS ${names[$POINTER]} view ${VIEW:-5}, 1x to 4x to 3x to 2x to 1x while moving, matching all positions."
  fi
done
