#!/bin/bash
# Linux, SDL2. Supply source dir, build dir, existing game installation.
set -eu
src=$1
build=$2
install=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export CHECKPOINT="$tmp/seen.state"
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd9.c" \
  "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
  "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/test"
args=()
while read -r click; do
    if [ "${click%%:*}" -ge 11000 ]; then break; fi
    args+=(--click "$click")
done < <(python3 "$src/tools/stage_route.py")
"$build/ogre" --data "$install" --user "$tmp/session" --no-sram --no-mods \
    --headless 11000 --save-state "10999:$tmp/map.state" "${args[@]}"
"$tmp/test" --data "$install" --user "$tmp/session" --hd-font --load-state "$tmp/map.state" --no-sram --no-mods --headless 1
