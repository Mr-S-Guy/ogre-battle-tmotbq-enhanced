#!/bin/bash
# Linux only. Arguments are source, native build and path to a local USA SNES file.
set -euo pipefail
ulimit -c 0
s=$(realpath "$1")
b=$(realpath "$2")
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
unset OGRE_INSTALL_DEST OGRE_INSTALL_DROP OGRE_INSTALL_PLAY HD49_PASTE
export OGRE_INSTALL_SHOT="$temp/event"
export HD49_INPUT="$temp/My Game (USA) ü.sfc"
cp "$3" "$HD49_INPUT"
cc -O2 ${HD19_TEST_FLAGS:-} -I"$s/src" $(sdl2-config --cflags) "$s"/src/installer/{main,gui,install}.c "$s"/checks/hd49_install_events.c  "$b/libogre_res.a" -Wl,--wrap=SDL_WaitEventTimeout $(sdl2-config --libs) -lm -o "$temp/driver"
for test in drop paste forwarding; do
  d="$temp/$test Game"
  mkdir "$d"
  cp "$b/ogre" "$d/ogre-hd50d"
  cp "$temp/driver" "$d/ogre-install"
  if [[ $test == paste ]];then export HD49_PASTE=1;fi
  if [[ $test == forwarding ]];then
    cp "$b/ogre-install" "$d/ogre-install"
    OGRE_INSTALL_DROP="$temp/nonexistent" timeout 90 "$d/ogre-hd50d" "$HD49_INPUT"
  else
    timeout 90 "$d/ogre-hd50d"
  fi
  test -s "$temp/event-done.png"
  rm "$temp/event-done.png"
  timeout 90 "$d/ogre-hd50d" --verify-install
  cmp "$3" "$HD49_INPUT"
  echo "PASS HD50d game launch to setup, $test, program and profile verification, unchanged input."
done
