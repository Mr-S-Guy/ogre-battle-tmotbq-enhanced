#!/bin/bash
# Linux, SDL2 and native CMake build. Run from an ordinary user's account.
# Arguments: source, build, game root. HD38_FIXTURES optionally names a
# new folder for the checkpoint sweep. All other files are temporary.
set -eu
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd38_campaign.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o "$tmp/check"
if [ -n "${HD38_FIXTURES:-}" ]; then
    HD38_FIXTURES=$(realpath -m "$HD38_FIXTURES")
    mkdir "$HD38_FIXTURES"
fi
cd "$tmp"
args=()
while read -r click; do args+=(--click "$click"); done < <(
    PYTHONPATH="$src/tools" python3 -c 'import stage_route;print(*stage_route.hd_tutorial(),sep="\n")'
)
runner=("$tmp/check" --data "$game" --user "$tmp/user" --no-sram --no-mods)
JOB=tutorial "${runner[@]}" --headless 84000 "${args[@]}"
JOB=next "${runner[@]}" --headless 1 --load-state entry1.state
JOB=resume "${runner[@]}" --headless 1 --load-state world_03.state
if [ -n "${HD38_FIXTURES:-}" ]; then cp ./*.state "$HD38_FIXTURES/"; fi
JOB=results "${runner[@]}" --headless 1 --load-state final_24.state
JOB=slots "${runner[@]}" --headless 1 --load-state save_19.state
JOB=rows "${runner[@]}" --headless 1 --load-state world_03.state
JOB=bar "${runner[@]}" --headless 1 --load-state combat_01.state
JOB=title "${runner[@]}" --headless 1 --load-state final_24.state
JOB=scroll "${runner[@]}" --headless 1 --load-state world_03.state
JOB=widget "${runner[@]}" --headless 1 --load-state widget_00.state
JOB=grid "${runner[@]}" --headless 1 --load-state name_00.state
JOB=rename "${runner[@]}" --headless 1 --load-state world_03.state
JOB=picker "${runner[@]}" --headless 1 --load-state world_03.state
for ending in {0..11}; do
    JOB=branch ENDING=$ending "${runner[@]}" --headless 1 --load-state story_24.state
done
