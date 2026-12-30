#!/bin/bash
# Linux, native interpreter build, Python 3.10+ with NumPy, SDL2 development files.
# Arguments are the source directory, native build and a private game install.
# Add 4 for a short before/after trace of the two observed collisions.
set -euo pipefail
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy OPENBLAS_NUM_THREADS=1
build_probe() {
    local base=$1
    shift
    cc -O2 -Wall -Wextra -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) \
        "$src/checks/$base.c" "$build"/CMakeFiles/ogre.dir/src/platform/*.o \
        "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm "$@" -o "$tmp/$base"
}
build_probe hd40_enemy_math -Wl,--wrap=headless_run
build_probe hd40_enemy -Wl,--wrap=run_frame -Wl,--wrap=hook_find -Wl,--wrap=mmio_read -Wl,--wrap=mmio_write
cd "$tmp"
if [[ $# == 3 ]]; then
    ./hd40_enemy_math --data "$game" --user "$tmp/math" --no-mods --no-sram --headless 1
fi
python3 -u -B "$src/checks/hd40_enemy.py" "$tmp/hd40_enemy" "$game" "${@:4}"
