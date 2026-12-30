#!/usr/bin/env bash
# Usage from a Linux shell: SOURCE BUILD windows|native OUTPUT
# First build the "ogre" target (interpreter, SDL2). Never link any game data.
set -eu
src=$(realpath "$1");build=$(realpath "$2");target=$3;output=$(realpath -m "$4")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export PYTHONDONTWRITEBYTECODE=1
PYTHONPATH="$src/tools" python3 - <<'PY' > "$tmp/hd40_clicks.inc"
import stage_route,json
for event in stage_route.hd_tutorial():
    print('"--click",',json.dumps(event),',')
PY
inc=("-ffile-prefix-map=$src=source" -I"$src/src" -I"$src/src/core" -I"$tmp")
defs=(-Dmain=hd40_game_entry -DSDL_MAIN_HANDLED -Dheadless_run=__wrap_headless_run)
objs=()
if test "$target" = windows; then
    cc=x86_64-w64-mingw32-clang
    cd "$build"
    inc+=(@CMakeFiles/ogre.dir/includes_C.rsp)
    for f in CMakeFiles/ogre.dir/src/platform/*.c.obj;do [[ $f == */main.c.obj ]] || objs+=("$f");done
    libs=(@CMakeFiles/ogre.dir/linkLibs.rsp -mconsole -lpsapi)
elif test "$target" = native; then
    cc=cc
    saved_flags=($(sdl2-config --cflags));saved_libs=($(sdl2-config --libs)); cd "$build"
    inc+=("${saved_flags[@]}")
    for f in CMakeFiles/ogre.dir/src/platform/*.c.o;do [[ $f == */main.c.o ]] || objs+=("$f");done
    libs=(libogre_engine.a libogre_res.a "${saved_libs[@]}" -lm)
else
    echo "Choose windows or native" >&2;exit 2
fi
"$cc" -std=gnu11 -O3 -DNDEBUG "${inc[@]}" "${defs[@]}" -c "$src/src/platform/main.c" -o "$tmp/entry.o"
"$cc" -std=gnu11 -O3 -Wall -Wno-unused-function -Wno-unused-variable -Wno-misleading-indentation "${inc[@]}" -c "$src/checks/hd40_endurance.c" -o "$tmp/test.o"
"$cc" "$tmp/test.o" "$tmp/entry.o" "${objs[@]}" "${libs[@]}" -o "$output"
