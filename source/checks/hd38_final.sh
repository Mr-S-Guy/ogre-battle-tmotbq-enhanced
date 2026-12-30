#!/bin/bash
# Linux. Supply source, native build, game root, optional test runner, and
# optionally a test-generated post-credits state with empty battery RAM.
# Without a fixture, use the same FIRESEAL route as run_final_screen_check.py.
set -eu
ulimit -c 0
src=$(realpath "$1")
build=$(realpath "$2")
game=$(realpath "$3")
runner=$(realpath "${4:-$build/ogre}")
fixture=""
if [ "$#" -ge 5 ]; then fixture=$(realpath "$5"); fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy PYTHONDONTWRITEBYTECODE=1
cd "$tmp"

# The original test seeds the battery header in a raw headless checkpoint.
# Also test the checksum-protected history format. Write the same synthetic
# slot to empty SRAM and let the game serialize and validate both copies.
cat > slot.c <<'EOF'
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "core/snes.h"
#include "game/guide_page.h"
#include "platform/platform.h"
#include "platform/savestate.h"
#include "ui/ui.h"
void run_frame(void);
int __wrap_headless_run(const Options *o) {
    assert(o->no_mods && o->no_sram && o->load_state);
    for(int i=0;i<3;i++) { run_frame(); ui_end_frame(); }
    assert((guide_page(-1)&GUIDE_PAGE_MASK)==GUIDE_RESULTS);
    for(size_t i=0;i<sizeof g_sram;i++) assert(!g_sram[i]);
    puts("PASS post-credits test fixture has empty SRAM");
    g_sram[2]=0xa7;
    g_sram[3]=0x0a;
    assert(history_save() && history_save());
    memset(g_sram,0,sizeof g_sram);
    assert(history_load(0) && g_sram[2]==0xa7 && g_sram[3]==0x0a);
    puts("PASS slot 1 round-tripped through the original state writer and loader");
    FILE *file=fopen("user/ogre.state.1","r+b");
    assert(file && !fseek(file,1024,SEEK_SET));
    int c=fgetc(file);
    assert(c!=EOF && !fseek(file,-1,SEEK_CUR) && fputc(c^1,file)!=EOF && !fclose(file));
    assert(!history_load(1) && g_sram[2]==0xa7 && g_sram[3]==0x0a);
    puts("PASS a damaged copy was rejected without changing the test slot");
    return 0;
}
EOF
cc -O2 -I"$src/src" -I"$src/src/core" $(sdl2-config --cflags) slot.c \
    "$build"/CMakeFiles/ogre.dir/src/platform/*.o "$build"/libogre_{engine,res}.a \
    $(sdl2-config --libs) -lm -Wl,--wrap=headless_run -o slot
if [ -n "$fixture" ]; then
    cp "$fixture" final.state
else
    python3 "$src/tools/late_states.py" "$runner" "$game" "$tmp" final
fi
test -s final.state
echo "PASS final state is present"
mkdir -p user
opts=(--data "$game" --user "$tmp/user" --no-sram --no-mods --interp)
./slot "${opts[@]}" --headless 3 --load-state final.state
play() {
    local file=$1 frames=$2
    shift 2
    "$runner" "${opts[@]}" --headless "$frames" --load-state "$file" "$@" 2>&1
}
other=()
for ((i=20;i<600;i+=40)); do other+=(--click "$i:128,100,r"); done
for ((i=40;i<600;i+=40)); do other+=(--click "$i:128,100,m"); done
play final.state 600 --hash > idle
play final.state 600 --hash "${other[@]}" > secondary
test "$(grep -c ' pc=' idle)" -eq 600
cmp idle secondary
echo "PASS right and middle clicks left all 600 frame hashes unchanged"
play final.state 1500 "${other[@]}" --trace-call 05:AD4F > untouched
if grep -q 'call 05:AD4F' untouched; then exit 1; fi
echo "PASS secondary clicks did not request a return to the title"
restart=(--click 10:128,100)
for ((i=140;i<800;i+=25)); do restart+=(--click "$i:128,100"); done
play final.state 1500 "${restart[@]}" --trace-call 05:AD4F > reboot
grep -q 'call 05:AD4F' reboot
echo "PASS left click reached title setup"
play final.state 1500 "${restart[@]}" --click 1000:90,127 --trace-call 05:B296 > newgame
grep -q 'call 05:B296 .* X=0000' newgame
echo "PASS New Game responded after returning to the title"
play user/ogre.state 1900 "${restart[@]}" --click 1000:167,129 --click 1400:200,130 \
    --trace-call 05:B296 --trace-call 00:827A > continue
grep -q 'call 05:B296 .* X=0001' continue
echo "PASS Continue remained available after the reset"
grep -q 'call 00:827A' continue
echo "PASS Continue loaded the saved slot"
