#!/bin/bash
# bash checks/hd49_scroll.sh SOURCE BUILD INSTALLED_GAME FIELD_CHECKPOINT
# Linux, SDL2 2.24+ and GNU ld. Uses temporary settings and no personal saves.
set -eu
ulimit -c 0
s=$(realpath "$1")
b=$(realpath "$2")
g=$(realpath "$3")
state=$(realpath "$4")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
objects=()
for o in "$b"/CMakeFiles/ogre.dir/src/platform/*.o;do
    [[ $o == */frontend.c.o ]] || objects+=("$o")
done
for mode in 0 1 2;do
    cc -std=gnu11 -O1 -DHD_TEST_DESKTOP=$mode -I"$s/src" -I"$s/src/core" $(sdl2-config --cflags) \
        "$s/checks/hd49_scroll.c" "${objects[@]}" "$b"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
        -Wl,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_CreateRenderer,--wrap=ui_mouse_wheel \
        -o "$tmp/check"
    "$tmp/check" --data "$g" --user "$tmp/$mode" --no-mods --no-sram --load-state "$state" >"$tmp/test.log"
    cat "$tmp/test.log"
    grep -q "PASS SDL wheel delivery.*profile $mode." "$tmp/test.log"
done
