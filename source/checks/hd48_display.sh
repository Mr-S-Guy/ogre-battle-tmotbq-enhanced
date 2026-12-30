#!/bin/bash
set -eu
src=$1
build=$2
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
shift 2
cc -O1 -Wall -Wextra -Wno-unused-function ${HD19_TEST_FLAGS:-} -I"$src/src" $(sdl2-config --cflags) \
   "$src/checks/hd48_display.c" "$src/src/platform/hdfont_data.c" "$build/libogre_res.a" \
   $(sdl2-config --libs) -lm -o "$tmp/check"
"$tmp/check" "$@"
