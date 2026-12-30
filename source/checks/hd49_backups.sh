#!/bin/bash
# Linux only. Pass source, native build, game and HD38 checkpoint directory.
# Uses a fresh private writable profile under a non-root account.
set -eu
ulimit -c 0
src=$(realpath "$1");build=$(realpath "$2");game=$(realpath "$3")
export CHECKPOINTS=$(realpath "$4")
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy BACKUP_TEST="$t/user"
mkdir "$BACKUP_TEST"
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd49_backups.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm -Wl,--wrap=headless_run,--wrap=mkdir,--wrap=fwrite,--wrap=rename -o "$t/check"
cd "$t"
./check --data "$game" --user "$BACKUP_TEST" --headless 1 --no-mods
