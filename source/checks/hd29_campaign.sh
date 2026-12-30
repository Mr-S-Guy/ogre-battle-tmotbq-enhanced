#!/bin/bash
# Linux, SDL2. All state changes are in a temporary directory.
set -eu
src=$1
build=$2
install=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
for name in hd29_campaign hd29_soak hd29_map_orders hd29_zoom; do
    cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/$name.c" \
      "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
      "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/$name"
done
args=()
while read -r click; do
    if [ "${click%%:*}" -gt 11100 ]; then break; fi
    args+=(--click "$click")
done < <(python3 "$src/tools/stage_route.py")
base=(--data "$install" --user "$tmp/user" --no-sram --no-mods)
"$build/ogre" "${base[@]}" --headless 11101 --save-state "11100:$tmp/world.state" "${args[@]}"
for id in {0..29}; do
    MAP_ID="$id" SNAPSHOT="$tmp/$id.state" "$tmp/hd29_campaign" "${base[@]}" --load-state "$tmp/world.state" --headless 1
done
python3 "$src/checks/hd29_endings.py" "$build/ogre" "$install" "$tmp/24.state"
SNAPSHOTS=$tmp "$tmp/hd29_soak" "${base[@]}" --headless 1
SNAPSHOTS=$tmp "$tmp/hd29_map_orders" "${base[@]}" --headless 1
SNAPSHOT="$tmp/zoom.state" "$tmp/hd29_zoom" "${base[@]}" --load-state "$tmp/0.state" --headless 1
