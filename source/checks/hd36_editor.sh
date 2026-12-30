#!/bin/bash
# Supply the frame 10999 checkpoint produced by the hd22.sh army route.
set -eu
src=$1 build=$2 game=$3 state=$4
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd36_editor.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
    -Wl,--wrap=headless_run -o "$tmp/editor"
go() { "$build/ogre" --data "$game" --user "$tmp/run" --no-mods --no-sram "$@"; }
go --load-state "$state" --headless 191 --click 10:109,105 --save-state "190:$tmp/editor.state"
go --load-state "$tmp/editor.state" --headless 94 --click 10:71,117 --save-state "93:$tmp/unit.state"
"$tmp/editor" --data "$game" --user "$tmp/test" --no-mods --no-sram --headless 1 --load-state "$tmp/unit.state"
