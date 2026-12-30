#!/bin/bash
set -eu
src=$1
build=$2
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd8.c" \
  "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm -o "$build/hd8-tests"
"$build/hd8-tests"
