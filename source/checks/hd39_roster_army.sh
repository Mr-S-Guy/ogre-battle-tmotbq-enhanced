#!/bin/bash
# Same 12200.state as checks/hd22.sh. The two equipment types and shops
# are staged by tools/army_route.py. Only the throwaway copy is touched.
set -eu
src=$(realpath "$1") build=$(realpath "$2") game=$(realpath "$3") states=$(realpath "$4")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1 PYTHONPATH="$src/tools"
cc -O2 -I"$src/src" -I"$src/src/core" -I"$src/checks" $(sdl2-config --cflags) "$src/checks/hd39_roster_army.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
    -Wl,--wrap=headless_run -o "$tmp/check"
cd "$tmp"
args=()
while read -r click;do args+=(--click "$click");done < <(python3 -c 'import army_route as r;print(*r.build_route().clicks,sep="\n")')
pokes=()
while read -r poke;do pokes+=(--poke16 "$poke");done < <(python3 -c 'import army_route as r;print(*["0:%X=%d"%(a,b) for _,a,b in r.start_pokes()],sep="\n")')
"$build/ogre" --data "$game" --user "$tmp/test" --no-mods --no-sram --headless 1 --load-state "$states/12200.state" "${pokes[@]}" --save-state "0:$tmp/start.state"
"$tmp/check" --data "$game" --user "$tmp/test" --no-mods --no-sram --headless 1 --load-state "$tmp/start.state" "${args[@]}"
