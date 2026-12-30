#!/bin/bash
# Linux. Run with the HD30 tutorial states or generate them from local data.
set -eu
src=$1
build=$2
game=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
states=${HD30_TEST_STATES:-$tmp}
if [ "$states" = "$tmp" ]; then
    args=()
    while read -r click;do args+=(--click "$click");done < <(PYTHONPATH="$src/tools" python3 -c 'import stage_route; print(*stage_route.hd_tutorial(),sep="\n")')
    for f in 15600 74600;do args+=(--save-state "$f:$tmp/$f.state");done
    "$build/ogre" --headless 74601 --data "$game" --user "$tmp/initial" --no-mods --no-sram "${args[@]}"
fi
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd31_frames.c" \
   "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
   "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/check"
for scene in 15600 74600;do
    export SCENE_STATE="$states/$scene.state"
    for RATE in 1 2 3 4; do
        export RATE
        cmd=("$tmp/check" --data "$game" --no-sram --no-mods --hd-font --headless 90 --user "$tmp/test")
        HD31_REFERENCE=1 "${cmd[@]}" > "$tmp/reference"
        "${cmd[@]}" > "$tmp/fast"
        test "$(wc -l <"$tmp/reference")" -eq 90
        cmp "$tmp/reference" "$tmp/fast"
        echo "PASS $scene at ${RATE}x. 90 matching center, side, text, PCM and RAM checksums."
    done
done
