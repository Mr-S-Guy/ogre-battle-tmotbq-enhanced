#!/usr/bin/env bash
# GNU/Linux, source, native build, local game installation, check name,
# optional checkpoints directory from hd38_campaign.sh. Writes to scratch.
set -eu
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
test=$4
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy HD40_TEMP="$tmp/user"
flags=(-Wl,--wrap=headless_run)
args=()
case "$test" in
    saves) flags+=(-Wl,--wrap=rename,--wrap=fwrite);;
    nickcommit) flags+=(-Wl,--wrap=rename);;
    slotguard) ;;
    soak|transitions) args+=(--no-sram);;
    *) echo "Choose saves, nickcommit, slotguard, soak or transitions" >&2;exit 2;;
esac
if [[ $test != saves ]]; then
    CHECKPOINTS=$(realpath "$5")
    export CHECKPOINTS
fi
cc -O3 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd40_$test.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm "${flags[@]}" -o "$tmp/check"
cd "$tmp"
mkdir "$HD40_TEMP"
./check --data "$game" --user "$HD40_TEMP" --no-mods --headless 1 "${args[@]}"
