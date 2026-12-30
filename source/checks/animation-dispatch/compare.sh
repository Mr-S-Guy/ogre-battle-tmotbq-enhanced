#!/usr/bin/env bash
# Run replay.py --all first. The final argument is its private output directory.
set -euo pipefail
ulimit -c 0
here=$(dirname "$(realpath "$0")")
source=$(realpath "$1")
build=$(realpath "$2")
old=$(realpath "$3")
base=$(realpath "$4")
game=$(realpath "$5")
states=$(realpath "$6")
compile(){
    cc -O3 -I"$1/src" -I"$1/src/core" $(sdl2-config --cflags) "$here/frames.c" \
        "$2"/CMakeFiles/ogre.dir/src/platform/*.o "$2"/libogre_{engine,res}.a \
        $(sdl2-config --libs) -lm -Wl,--wrap=headless_run,--wrap=ppu_render_line \
        -o "$states/$3" "$4"
}
compile "$old" "$base" constant -DNATIVE_REFERENCE
compile "$source" "$build" varying -DHD47_PROBE
cd "$states"
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
awk '$2~/^C/{ $3=sprintf("%02x",substr($2,2)+0);$4=-2 } {print}' natural.txt targets.txt >render-cases.txt
CYCLE=0 ./constant --data "$game" --user "$states/ref-user" --no-sram --no-mods --headless 1 <render-cases.txt >constant.log
CYCLE=1 ./varying --data "$game" --user "$states/new-user" --no-sram --no-mods --headless 1 <render-cases.txt >varying.log
python3 "$here/compare.py" constant.log varying.log comparison.csv
