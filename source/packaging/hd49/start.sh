#!/bin/sh
# Always launch from the extracted folder, independent of the desktop's cwd.
set -eu
cd -P "$(dirname "$0")"
problem(){
    printf '%s\n' "$1" >&2
    if command -v zenity >/dev/null 2>&1; then zenity --error --text="$1" || true
    elif command -v kdialog >/dev/null 2>&1; then kdialog --error "$1" || true
    fi
    exit 1
}
[ -x ./ogre-hd49 ] && [ -x ./ogre-install ] || problem "Extract the entire HD49 archive to a writable folder. Check that ogre-hd49 and ogre-install are executable."
if command -v ldd >/dev/null 2>&1; then
    if LC_ALL=C ldd ./ogre-hd49 ./ogre-install 2>&1 | grep -Fq 'not found'; then
        problem "A system library is missing. Install the SDL2 runtime and check ldd ./ogre-hd49 in this folder. On older systems use the source build."
    fi
fi
exec ./ogre-hd49 "$@"
