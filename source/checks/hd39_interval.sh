#!/bin/bash
set -eu
src=$(realpath "$1")
shift
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc -O2 -I"$src/src" $(sdl2-config --cflags) "$src/checks/hd39_interval.c" "$src/src/platform/audio_output.c" $(sdl2-config --libs) -o "$tmp/interval"
SDL_AUDIODRIVER=dummy "$tmp/interval" "$@"
