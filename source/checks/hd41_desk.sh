#!/usr/bin/env bash
# Linux: source, CMake build, installed data, 74600.state, optional HD40a source.
# Use a disposable local combat fixture. No game images or audio are retained.
set -euo pipefail
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
export HD41_STATE="$(realpath "$4")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
run_check() {
    local variant=$1 ppu=$2
    shift 2
    cc -O2 -Wall -Wno-misleading-indentation "$@" -I"$ppu/src" -I"$ppu/src/core" $(sdl2-config --cflags) \
      "$src/checks/hd41_desk.c" "$build"/CMakeFiles/ogre.dir/src/platform/*.o \
      "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
      -Wl,--wrap=headless_run -Wl,--wrap=ppu_render_line -o "$tmp/$variant"
    for font in hd-font no-hd-font; do
        "$tmp/$variant" --data "$game" --user "$tmp/$variant-$font-user" --no-sram --no-mods \
            --"$font" --headless 64 >"$tmp/$variant-$font"
    done
}
run_check new "$src" -DHD41_CHECK_SPARSE
echo 'PASS combat extension under both fonts with independent full-row composition.'
if [[ $# -ge 5 ]]; then
    run_check baseline "$(realpath "$5")"
    for font in hd-font no-hd-font; do
        cmp "$tmp/baseline-$font" "$tmp/new-$font"
        echo "PASS $font. All 64 center and side images, glyphs, RAM and audio match the baseline at 1x through 4x. 2048 synthetic scanlines across modes 0 to 7 also match."
    done
fi
