#!/bin/bash
# Linux, SDL 2.24+ headers and runtime. Use temporary states only.
set -eu
src=$1
build=$2
install=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd29.c" \
   "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
   "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
   -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_SetWindowFullscreen,--wrap=run_frame,--wrap=pace_fast,--wrap=state_save,--wrap=state_load,--wrap=write_png,--wrap=SDL_GetKeyboardState \
   -o "$tmp/hd29"
# Use states from the same reproducible routes as hd25.sh. No game data is included.
states=${HD25_TEST_STATES:-$tmp}
if [ "$states" = "$tmp" ]; then
    HD27_PREPARE_ONLY=1 python3 "$src/checks/hd25_routes.py" "$src" "$build/ogre" "$install" "$tmp" "$tmp/hd29"
fi
check() {
    echo "$1 / $2 / $3 / $4 / $5"
    CASE=$1 PROFILE=$3 SCENE=$4 "$tmp/hd29" --data "$install" --user "$tmp/session" --no-sram --no-mods \
        --load-state "$states/$2.state" --"$5"
}
set -o pipefail
for profile in 1 4 5; do
    for tilt in 0 9830 16384 24576 32767 -1; do
        export TILT=$tilt
        check field 24/12200 "$profile" 5 no-hd-font
        check target target "$profile" 5 no-hd-font
        check world world "$profile" 8 no-hd-font
    done
done | tee "$tmp/results"
python3 - "$tmp/results" <<'PY'
import sys
results={}
for line in open(sys.argv[1]):
    if line.startswith('TRAVEL '):
        _,scene,p,v,d=line.split()
        results.setdefault((scene,int(p)),{})[int(v)]=int(d)
for scene in ['field','target','world']:
    for p in [1,4,5]:
        v=results[scene,p]
        print('Travel in 20 frames at rest, 30%, 50%, 75%, full and WASD:',scene,p,*v.values())
        assert v[0]==0 < v[9830] < v[16384] < v[24576] < v[32767]==v[-1]
        assert v==results[scene,1]
print('PASS variable speed, fixed pointer, release, full tilt and keyboard at identical speed.')
PY
