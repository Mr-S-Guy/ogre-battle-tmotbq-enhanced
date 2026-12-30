#!/bin/bash
set -eu
src=$1
build=$2
cc -O2 -I"$src/src" -I"$src/src/core" "$src/checks/hd10.c" "$build/libogre_engine.a" "$build/libogre_res.a" -lm -o "$build/hd10-tests"
"$build/hd10-tests"
