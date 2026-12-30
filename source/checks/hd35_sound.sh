#!/bin/bash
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
    for f in 12200 74600;do args+=(--save-state "$f:$tmp/$f.state");done
    "$build/ogre" --headless 74601 --data "$game" --user "$tmp/initial" --no-mods --no-sram "${args[@]}"
fi
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd35_sound.c" \
   "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
   $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/check"
MENU_STATE="$states/12200.state" FIGHT_STATE="$states/74600.state" \
 "$tmp/check" --data "$game" --no-sram --no-mods --headless 1 --user "$tmp/test"
