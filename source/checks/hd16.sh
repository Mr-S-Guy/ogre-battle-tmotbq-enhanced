#!/bin/bash
# Linux, SDL2. Supply source dir, build dir, existing game installation.
set -eu
src=$1
build=$2
install=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/hd16.c" \
  "$src"/src/platform/{main,frontend,headless,hdfont,hdfont_data,pacing,audio_output,paths,osd,savestate}.c \
  "$build"/libogre_{engine,res}.a $(sdl2-config --libs) -lm -Wl,--wrap=run_frame -o "$tmp/test"
args=()
while IFS= read -r click; do
    # The scripted route uses the rolled map. The unfolded marker is
    # 44 pixels farther east in the widescreen fixture.
    case "$click" in
        11230:*|11260:*) click=${click/192,92/236,92} ;;
    esac
    if [ "${click%%:*}" -lt 12200 ]; then args+=(--click "$click"); fi
done < <(PYTHONPATH="$src/tools" python3 -c 'import army_route as a; print(*a.start_clicks(),sep="\n")')
"$tmp/test" --data "$install" --user "$tmp/session" --no-sram --no-mods \
   --hd-font --headless 12201 "${args[@]}"
