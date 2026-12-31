#!/usr/bin/env bash
# Linux with SDL 2.24+, GCC and GNU ld. Use an active field_00 checkpoint.
set -euo pipefail
ulimit -c 0
s=$(realpath "$1"); b=$(realpath "$2"); g=$(realpath "$3"); field=$(realpath "$4")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy SDL_RENDER_DRIVER=software
{
    echo '#define SDL_MAIN_HANDLED'
    echo '#include <assert.h>'
    echo 'static int caughtquit,caughtload;'
    sed '/^#include "pause_menu.h"/a static void check_input_batch(PauseMenu *, GamePad *, MenuPointer *);
    /^            SDL_RenderPresent(ren);/a\            check_input_batch(\&menu,pads,\&cursor);
    /^        if(menu.quit) running=0;/i\        caughtquit=menu.quit; caughtload=menu.load; menu.quit=menu.load=0;
    ' "$s/src/platform/frontend.c"
    cat "$s/checks/hd50_input.h"
} > check.c
objs=()
for o in "$b"/CMakeFiles/ogre.dir/src/platform/*.o; do
    [[ $o == */frontend.c.o ]] || objs+=("$o")
done
cc -std=gnu11 -O2 -I"$s/src" -I"$s/src/core" -I"$s/src/platform" $(sdl2-config --cflags) \
  check.c "${objs[@]}" "$b"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
  -Wl,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_CreateRenderer,--wrap=history_save,--wrap=history_load -o check
for p in 0 1 2 3 4;do
    for n in 0 1 2;do
        PROFILE="$tmp/profile-$p-$n"
        PROBE=$p CONTROLLER=$n timeout 75 ./check --data "$g" --user "$PROFILE" \
             --no-sram --no-mods --load-state "$field" > test.log 2>&1 || { tail -n 12 test.log; exit 1; }
        grep -E '^(DONE|RESULT|PASS 20 gameplay|PASS [0-9]+ split menu|Device profile)' test.log
    done
done
