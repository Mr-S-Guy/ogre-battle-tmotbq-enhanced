#!/bin/bash
# Arguments: HD46 source, native build, game root, hd38_campaign fixture
# directory. Optionally supply HD45 source and build as a fifth/sixth pair
# to compare the original center and native timing with the previous build.
# Each route uses fresh processes. All saves are temporary.
set -euo pipefail
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
regular=$(realpath "$4/story_24.state")
here=$(cd "$(dirname "$0")" && pwd)
if test "$#" -eq 6; then
    reference=$(realpath "$5")
    oldbuild=$(realpath "$6")
else
    test "$#" -eq 4
fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cflags=$(sdl2-config --cflags);libs=$(sdl2-config --libs)
cd "$tmp"
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
unset BASELINE SNAPSHOTS
jobs=${ENDING_JOBS:-3}
[[ "$jobs" =~ ^[1-9][0-9]*$ ]]
compile_runner() {
    local source=$1 tree=$2 check=$3 target=$4 extra=$5
    cc -O3 -I"$source/src" -I"$source/src/core" $cflags "$here/$check.c" \
       "$tree"/CMakeFiles/ogre.dir/src/platform/*.o "$tree"/libogre_{engine,res}.a \
       $libs -lm -Wl,--wrap=headless_run$extra -o "$target"
}
common=(--data "$game" --no-sram --no-mods --headless 1)
compile_runner "$src" "$build" hd46_endings_bonus bonus ",--wrap=run_frame"
CASE=0 SCRATCH="$tmp/roundtrip.state" ./bonus "${common[@]}" --user "$tmp/bonus-user"
run_routes() {
    local program=$1 i pid input
    local -a pids=()
    for i in {0..12};do
        input="$regular"
        if test "$i" = 12; then input="$tmp/story_29.state";fi
        ENDING="$i" "./$program" "${common[@]}" --user "$tmp/$program-user-$i" --load-state "$input" > "$program-$i.log" &
        pids+=("$!")
        if (( ${#pids[@]} >= jobs || i == 12 ));then
            local failed=0
            for pid in "${pids[@]}";do wait "$pid" || failed=1;done
            if ((failed));then cat "$program"-*.log;return 1;fi
            pids=()
        fi
    done
    cat "$program"-{0..12}.log | tee "$program.log"
    test "$(grep -c '^Ending ' "$program.log")" = 13
}
compile_runner "$src" "$build" hd46_endings enhanced ""
run_routes enhanced
echo "PASS 13 native ending scripts, 3 epilogue palettes, credits and final results."
if test "$#" -eq 6; then
    compile_runner "$reference" "$oldbuild" hd46_endings original ""
    export BASELINE=1
    run_routes original
    for build in enhanced original;do
        sed -E 's/Dark edges [0-9]+\/[0-9]+\. //' "$build.log" > "$build.center"
    done
    cmp original.center enhanced.center
    echo "PASS original frame timings, palette indices, script addresses and sampled castle center hashes match HD45."
fi
