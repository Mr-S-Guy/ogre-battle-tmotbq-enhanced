#!/bin/bash
# Use the opening army checkpoints from hd22.sh. Source and build paths,
# the game data root, and the directory with 10999.state and 12200.state.
set -eu
src=$(realpath "$1") build=$(realpath "$2") game=$(realpath "$3") states=$(realpath "$4")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
# Optional HD48_ROSTER_SAMPLE=1 samples just the last frame of each
# interaction in the name checks. Default runs still draw every frame.
extra=()
if [[ ${HD48_ROSTER_SAMPLE:-0} == 1 ]];then extra+=(-DHD48_ROSTER_SAMPLE);fi
cc -O2 "${extra[@]}" -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd39_roster.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
    -Wl,--wrap=headless_run -o "$tmp/check"
cd "$tmp"
scene() {
    local input=$1 dest=$2 frame=$3
    shift 3
    "$build/ogre" --data "$game" --no-mods --user "$tmp/run" --no-sram --load-state "$input" \
        --headless "$((frame+1))" --save-state "$frame:$tmp/$dest.state" "$@"
}
scene "$states/10999.state" editor 190 --click 10:109,105
scene "$tmp/editor.state" unit 93 --click 10:71,117
scene "$tmp/unit.state" status 142 --click 10:30,115,h --click 30:30,115
scene "$states/12200.state" deploy 1380 --click 10:128,100,r --click 100:86,118,h --click 130:86,118 \
    --click 300:110,28 --click 500:128,100 --click 700:64,175 --click 980:112,86 --click 1260:200,200,r
scene "$tmp/deploy.state" field 60 --click 4:112,95
scene "$tmp/field.state" member 80 --click 10:136,58
export UNITS="$tmp/unit.state" DEPLOY="$tmp/deploy.state"
export ROUNDTRIP="$tmp/named.state" FIELD="$tmp/field.state" MEMBER="$tmp/member.state"
"$tmp/check" --data "$game" --user "$tmp/test" --no-mods --no-sram --headless 1 --load-state "$tmp/status.state"
