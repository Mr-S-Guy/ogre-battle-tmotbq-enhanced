#!/bin/bash
# Local source build for Mac. No download, ROM extraction, or system changes.
set -eu
cd -P "$(dirname "$0")"
if [ "$(uname -s)" != Darwin ]; then
  echo "Use this script on macOS. See BUILD.txt for Linux and Windows."; exit 1
fi
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
for tool in cmake python3 cc; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "Missing $tool. This source build needs the command line developer tools, CMake, Python 3 and SDL2.";exit 1
  fi
done
if [ ! -e source/CMakeLists.txt ]; then
  echo "Keep this script next to the HD50d source directory.";exit 1
fi
if command -v brew >/dev/null 2>&1 && sdl=$(brew --prefix sdl2 2>/dev/null); then
  export CMAKE_PREFIX_PATH="$sdl${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}"
fi
cmake -S source -B build-mac -DCMAKE_BUILD_TYPE=Release -DOGRE_RECOMP=OFF -DOGRE_PLAYER=ON
cmake --build build-mac --config Release --target ogre ogre-install -j 2
out=OgreBattle-HD50d
if [ -e "$out" ] || [ -L "$out" ]; then
  echo "Move the previous output folder before building again."
  exit 1
fi
mkdir -m 700 "$out"
cmake --install build-mac --config Release --prefix "$PWD/$out" --strip
echo "Build complete. Run ./OgreBattle-HD50d/ogre-hd50d to start setup."
