#!/bin/bash
# bash checks/hd40_devices_soak.sh SOURCE BUILD INSTALL STATES
# STATES holds disposable HD30 12200.state and 74600.state fixtures.
# Run on a quiet machine. HD40_SECONDS defaults to one wall-clock hour.
# No mocks of time, output storage, presentation, or game execution.
set -euo pipefail
ulimit -c 0
src=$(realpath "$1")
checks=$(cd "$(dirname "$0")" && pwd)
build=$(realpath "$2")
game=$(realpath "$3")
states=$(realpath "$4")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
export HD40_SECONDS=${HD40_SECONDS:-3600} HD40_HEIGHT=${HD40_HEIGHT:-720}
font=${HD40_FONT:-hd-font}
[[ $HD40_SECONDS =~ ^[1-9][0-9]*$ && $HD40_SECONDS -ge 60 ]]
[[ $HD40_HEIGHT =~ ^[1-9][0-9]*$ && $HD40_HEIGHT -ge 360 && $HD40_HEIGHT -le 2160 ]]
[[ $font == hd-font || $font == no-hd-font ]]
wrap=()
for x in SDL_OpenAudioDevice SDL_PauseAudioDevice SDL_CloseAudioDevice SDL_CreateRenderer \
    SDL_GetMouseFocus SDL_GetKeyboardFocus SDL_RenderCopy SDL_UpdateTexture SDL_PollEvent \
    SDL_RenderPresent history_load pace_batch run_frame output_queue apu_reserve SDL_Delay;do
    wrap+=("-Wl,--wrap=$x")
done
cc -O2 -Wall -Wno-unused-function -Wno-misleading-indentation -I"$src/src" -I"$src/src/core" \
    $(sdl2-config --cflags) "$checks/hd40_devices_soak.c" \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm "${wrap[@]}" -o "$tmp/check"
cd "$tmp"
mkdir user
cp "$states/12200.state" user/ogre.state
cp "$states/74600.state" user/ogre.state.1
echo "FRONTEND $font"
timeout --kill-after=15s "$((HD40_SECONDS+90))" ./check --data "$game" --user "$tmp/user" --no-sram --no-mods \
    --"$font" --load-state "$tmp/user/ogre.state" | tee results
cat user/hd-audio.log
python3 - <<'PY'
from pathlib import Path
import os,re
text=Path('results').read_text()
app=Path('user/hd-audio.log').read_text()
def pairs(s):return {k:float(v) for k,v in re.findall(r'(\w+)=([0-9.]+)',s)}
done=pairs(next(x for x in text.splitlines() if x.startswith('DONE ')))
counters=pairs(app)
assert done['seconds']>=int(os.environ['HD40_SECONDS'])
assert done['ticks']==counters['frames'] and done['active']==counters['active_presentations']
assert done['menus']==counters['menu_frames'] and done['wheel']==counters['wheel_events']
assert done['active']+done['menus']==counters['queued_blocks']
assert done['underruns']==counters['device_underruns'] and done['missing']==counters['missing_frames']
fail=[x for x in ('device_underruns','missing_frames','queue_errors','queue_full','skipped_presentations') if counters[x]]
if done['render_errors']:fail.append('render_errors')
if fail:raise SystemExit('CHECK FAILED '+', '.join(fail))
print('PASS live SDL frontend, complete time, loads, rendering, menus and callback delivery')
PY
