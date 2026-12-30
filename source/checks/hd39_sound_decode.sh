#!/bin/bash
# Standalone Linux BRR regression. Requires a C compiler with UBSan.
set -eu
src=$(realpath "$1")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
ulimit -c 0
cc -O2 -ffunction-sections -fdata-sections -I"$src/src" -I"$src/src/core" \
 -fsanitize=undefined -fno-sanitize-recover=undefined "$src/checks/hd39_sound_decode.c" \
 -lm -Wl,--gc-sections -o "$tmp/decode"
"$tmp/decode"
