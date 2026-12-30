#!/bin/bash
# Linux, SDL 2.24+ headers and runtime. Use temporary states only.
set -eu
src=$1
build=$2
install=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd17_audio.c" \
   "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
   "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
   -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=run_frame,--wrap=pace_batch,--wrap=pace_runs_frame,--wrap=output_queue,--wrap=SDL_RenderPresent \
   -o "$tmp/hd17"
states=${HD17_TEST_STATES:-$tmp}
if [ "$states" = "$tmp" ]; then
    args=()
    while IFS= read -r click; do
        if [ "${click%%:*}" -lt 12200 ]; then args+=(--click "$click"); fi
    done < <(PYTHONPATH="$src/tools" python3 -c 'import army_route as a; print(*a.start_clicks(),sep="\n")')
    "$build/ogre" --data "$install" --user "$tmp/start" --no-sram --no-mods --headless 12201 \
      --save-state "1200:$tmp/1200.state" --save-state "4350:$tmp/4350.state" \
      --save-state "10999:$tmp/10999.state" --save-state "12200:$tmp/12200.state" "${args[@]}"
fi

"$tmp/hd17" --data "$install" --user "$tmp/play" --hd-font --no-sram --no-mods --load-state "$states/12200.state"
cat "$tmp/play/hd-audio.log"
HD18_RT=1 "$tmp/hd17" --data "$install" --user "$tmp/trigger" --hd-font --no-sram --no-mods --load-state "$states/12200.state"
cat "$tmp/trigger/hd-audio.log"

HD19_LT=1 "$tmp/hd17" --data "$install" --user "$tmp/guide" --hd-font --no-sram --no-mods --load-state "$states/12200.state"
cat "$tmp/guide/hd-audio.log"

echo '4x battlefield'
mkdir -p "$tmp/steady"
printf 'map=4\ncombat=1\n' > "$tmp/steady/hd-settings.ini"
HD31_4X=1 "$tmp/hd17" --data "$install" --user "$tmp/steady" --hd-font --no-sram --no-mods --load-state "$states/12200.state"
cat "$tmp/steady/hd-audio.log"

if [ -n "${HD30_TEST_STATES:-}" ]; then
    echo '4x combat'
    mkdir -p "$tmp/fight"
    printf 'map=1\ncombat=4\n' > "$tmp/fight/hd-settings.ini"
    HD31_4X=1 HD31_COMBAT=1 "$tmp/hd17" --data "$install" --user "$tmp/fight" --hd-font --no-sram --no-mods --load-state "$HD30_TEST_STATES/74600.state"
    cat "$tmp/fight/hd-audio.log"
fi
