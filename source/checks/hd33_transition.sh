#!/bin/bash
# Arguments are the source tree, native build, installation, and an
# optional FIGHT IT OUT! save. Tests only use a temporary user directory.
set -eu
src=$1 build=$2 game=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd33_transition.c" \
   "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
   $(sdl2-config --libs) -lm -Wl,--wrap=run_frame -o "$tmp/test"
state=${4:-}
if [[ -z $state ]]; then
    args=()
    while read -r click;do args+=(--click "$click");done < <(PYTHONDONTWRITEBYTECODE=1 PYTHONPATH="$src/tools" python3 -c 'import stage_route; print(*stage_route.hd_tutorial(),sep="\n")')
    state="$tmp/start.state"
    export STAGE_CLEAR=1
    "$build/ogre" --headless 73901 --data "$game" --user "$tmp/initial" --no-mods --no-sram "${args[@]}" --save-state "73900:$state"
fi
for pair in ${PAIRS:-41 14 23 32}; do
    export MAP=${pair:0:1} FIGHT=${pair:1:1} N=${TICKS:-5100}
    "$tmp/test" --data "$game" --user "$tmp/user" --no-sram --no-mods --headless "$N" --load-state "$state"
done
