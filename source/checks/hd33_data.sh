#!/bin/bash
# Requires a native Release build and the US game data.
set -euo pipefail
src=$1 build=$2 game=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for check in hd33_tables hd33_effects;do
    cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) "$src/checks/$check.c" \
       "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
       $(sdl2-config --libs) -lm -Wl,--wrap=run_frame -o "$tmp/$check"
done
args=(--data "$game" --headless 1 --user "$tmp/user" --no-sram --no-mods)
"$tmp/hd33_tables" "${args[@]}" | python3 "$src/checks/hd33_tables.py" "$game"
"$tmp/hd33_effects" "${args[@]}" > "$tmp/levels"
python3 - "$tmp/levels" <<'PY'
import sys,statistics
rows=[s.split() for s in open(sys.argv[1])]
levels={r[0]:float(r[-1]) for r in rows if int(r[2])}
median=statistics.median(levels.values())
assert len(levels)>100 and abs(levels['0b']/median-1)<0.01
print('PASS',len(levels),'audible requests, half-second RMS median',median,'preview',levels['0b'])
PY
