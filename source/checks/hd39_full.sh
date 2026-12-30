#!/bin/bash
# Native Linux test with the local installed data. Fresh boot per case.
# Source directory, native CMake build, game root, first case, count, results folder.
set -eu
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
first=$4
count=$5
mkdir -p "$6"
results=$(realpath "$6")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
cc -O3 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd39_full.c" \
   "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
   $(sdl2-config --libs) -lm -Wl,--wrap=headless_run,--wrap=run_frame,--wrap=apu_take_samples -o "$tmp/runner"
args=()
while read -r click; do args+=(--click "$click"); done < <(
 PYTHONPATH="$src/tools" python3 -c 'import stage_route;print(*stage_route.hd_tutorial(),sep="\n")'
)
for ((id=first;id<first+count;id++));do
    test ! -e "$results/$id.log"
    here=$(mktemp -d "$tmp/instance.XXXXXXXX")
    (cd "$here"; CASE=$id "$tmp/runner" --data "$game" --user "$here/user" --no-sram --no-mods --headless 84000 "${args[@]}") > "$results/$id.log" 2>&1
    grep "^DONE $id " "$results/$id.log"
    rm -rf "$here"
done
