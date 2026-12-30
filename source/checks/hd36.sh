#!/bin/bash
# Native Release build, installed US data. All newly created files are temporary.
set -euo pipefail
src=$1 build=$2 game=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
export HD17_TEST_STATES=${HD17_TEST_STATES:-$tmp/army}
export HD30_TEST_STATES=${HD30_TEST_STATES:-$tmp/tutorial}
if [ "$HD17_TEST_STATES" = "$tmp/army" ]; then
    mkdir "$tmp/army"
    args=()
    while read -r click;do
        if [ "${click%%:*}" -lt 12200 ];then args+=(--click "$click");fi
    done < <(PYTHONPATH="$src/tools" python3 -c 'import army_route as a; print(*a.start_clicks(),sep="\n")')
    for f in 10999 12200;do args+=(--save-state "$f:$tmp/army/$f.state");done
    "$build/ogre" --headless 12201 --data "$game" --user "$tmp/start" --no-mods --no-sram "${args[@]}"
fi
if [ "$HD30_TEST_STATES" = "$tmp/tutorial" ]; then
    mkdir "$tmp/tutorial"
    args=()
    while read -r click;do args+=(--click "$click");done < <(PYTHONPATH="$src/tools" python3 -c 'import stage_route; print(*stage_route.hd_tutorial(),sep="\n")')
    for f in 15600 74600;do args+=(--save-state "$f:$tmp/tutorial/$f.state");done
    "$build/ogre" --headless 74601 --data "$game" --user "$tmp/initial" --no-mods --no-sram "${args[@]}"
fi
run_check(){ bash "$src/checks/$1.sh" "$src" "$build" "$game" "${@:2}"; }
run_check hd36_roster "$HD17_TEST_STATES/10999.state"
run_check hd36_editor "$HD17_TEST_STATES/10999.state"
run_check hd36_reserve "$HD17_TEST_STATES/12200.state"
HEIGHT=1080 run_check hd36_scroll "$HD30_TEST_STATES/15600.state"
HEIGHT=1440 run_check hd36_scroll "$HD30_TEST_STATES/15600.state"
STALL=1 HEIGHT=1440 run_check hd36_scroll "$HD30_TEST_STATES/15600.state"
HD36_STALL=1 run_check hd17_audio | tee "$tmp/stress"
test "$(grep -c 'device_underruns=0 missing_frames=0 ' "$tmp/stress")" -eq 5
test "$(grep -c 'skipped_presentations=0 ' "$tmp/stress")" -eq 5
