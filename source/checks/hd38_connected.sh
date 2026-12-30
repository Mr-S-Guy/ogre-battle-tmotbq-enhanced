#!/bin/bash
set -eu
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
export RATES=${4:-11}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
cc -O3 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd38_connected.c" \
 "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
 $(sdl2-config --libs) -lm -Wl,--wrap=headless_run,--wrap=run_frame -o "$tmp/connected"
args=()
while read -r click; do args+=(--click "$click"); done < <(
 PYTHONPATH="$src/tools" python3 -c 'import stage_route;print(*stage_route.hd_tutorial(),sep="\n")'
)
cd "$tmp"
"$tmp/connected" --data "$game" --user "$tmp/user" --no-sram --no-mods --headless 84000 "${args[@]}"
