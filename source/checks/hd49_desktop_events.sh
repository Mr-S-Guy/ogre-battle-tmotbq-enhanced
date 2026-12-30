#!/usr/bin/env bash
# Linux, SDL2, GNU linker. Arguments: source build game field_00.state
# Only the frontend changes between runs. SDL devices and focus are simulated.
set -eu
ulimit -c 0
s=$(realpath "$1"); b=$(realpath "$2"); g=$(realpath "$3"); field=$(realpath "$4")
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy SDL_RENDER_DRIVER=software
obj=()
for f in "$b"/CMakeFiles/ogre.dir/src/platform/*.o;do
    if [[ $f != */frontend.c.o ]]; then obj+=("$f"); fi
done
flags=($(sdl2-config --cflags)); libs=($(sdl2-config --libs))
cd "$d"
for mode in 0 1 2;do
    cc -O1 -DHD_TEST_DESKTOP=$mode -I"$s/src" -I"$s/src/core" "${flags[@]}" \
        "$s/checks/hd49_desktop_events.c" "$s/src/platform/frontend.c" "${obj[@]}" \
        "$b"/libogre_{engine,res}.a "${libs[@]}" -lm \
        -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_GetMouseFocus,--wrap=SDL_RenderPresent \
        -Wl,--wrap=SDL_SetWindowFullscreen,--wrap=SDL_GetKeyboardState,--wrap=run_frame \
        -Wl,--wrap=history_save,--wrap=history_load,--wrap=write_png -o desktop
    ./desktop --data "$g" --no-mods --no-sram --hd-font --user "$d/user-$mode" --load-state "$field" \
        >out 2>err || { cat err; exit 1; }
    grep '^PASS ' out || { cat err; exit 1; }
done
