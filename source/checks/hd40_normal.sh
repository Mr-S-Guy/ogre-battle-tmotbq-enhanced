#!/bin/bash
# Linux, SDL2, Python 3, GNU ld and a native CMake build of this tree.
# Arguments: source, build, installed game root, first case, count, log directory.
# Use 0 50 for all cases. Scratch data is isolated from any installed saves.
set -euo pipefail
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
first=$4
count=$5
[[ $first =~ ^(0|[1-9][0-9]?)$ && $count =~ ^[1-9][0-9]?$ ]]
((first+count<=50))
mkdir -p "$6"
logs=$(realpath "$6")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
cc -O3 -Wall -Wextra -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) \
    "$src/checks/hd40_normal.c" "$build"/CMakeFiles/ogre.dir/src/platform/*.o \
    "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/runner"
cd "$tmp"
PYTHONPATH="$src/tools" python3 -c 'import stage_route; print(*stage_route.hd_tutorial(),sep="\n")' > tutorial.txt
args=()
while read -r click; do args+=(--click "$click"); done < tutorial.txt
for ((id=first;id<first+count;id++)); do
    log="$logs/$id.log"
    test ! -e "$log"
    font=--no-hd-font
    if ((id>=25)); then font=--hd-font; fi
    here=$(mktemp -d "$tmp/instance.XXXXXXXX")
    (cd "$here"; CASE=$id "$tmp/runner" --data "$game" --user "$here/user" --no-sram --no-mods \
      "$font" --headless 84000 "${args[@]}") > "$log" 2>&1
    grep "^DONE $id " "$log"
    rm -rf "$here"
done
