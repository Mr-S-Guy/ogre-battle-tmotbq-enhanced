// Real game rollovers, no test hooks. Only the starting conditions change.
// The runner uses a temporary history and immutable campaign fixtures.
#define SDL_MAIN_HANDLED
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snes.h"
#include "core/cpu.h"
#include "platform/pad_guide.h"
#include "platform/display_hint.h"
#include "platform/paths.h"
#include "platform/savestate.h"
#include "game/names.h"
#include "game/name_session.h"
#include "platform/platform.h"
#include "platform/pause_menu.h"

extern void run_frame(void);
enum { SAFE_NOON, FIRST_LOSS, REVISIT };
typedef struct { int id,cleared,day,score,lost; } Expected;
static Expected slots[STATE_SLOTS];
static int stage,trial,initial,frame;
static unsigned cases,old_loads,directs,history,rotated,debited,blocked,hit_zero;
static unsigned char before[sizeof g_wram];

#define CHECK(expr) do { if(!(expr)) { \
    fprintf(stderr,"FAIL map %d trial %d initial %d frame %d at %02d:%02d day %d rep %d line %d, %s\n", \
            stage,trial,initial,frame,ram8(0x1571),ram8(0x1572),ram16(0x1657),ram8(0x157c),__LINE__,#expr); \
    exit(1); \
} } while(0)

static void inspect(Expected e) {
    MapDays d={.show=1};
    CHECK(ram8(0x15fc)==e.id && ram8(0x157c)==e.score && ram16(0x1657)==e.day);
    memcpy(before,g_wram,sizeof before);
    days_read(&d,GUIDE_PLAY);
    CHECK(!memcmp(before,g_wram,sizeof before));
    CHECK(d.show && d.active && d.cleared==e.cleared && d.elapsed==e.day);
    CHECK(d.limit==(e.cleared?0:ram16(0x1655)));
    if(d.lost!=e.lost || d.at_floor!=(e.score==0))
        fprintf(stderr,"Expected lost %d floor %d, read lost %d floor %d\n",
                e.lost,e.score==0,d.lost,d.at_floor);
    CHECK(d.lost==e.lost && d.at_floor==(e.score==0));
}

// A legacy state has no tracker metadata. Read it immediately after loading,
// before UI resets or the next clock tick could hide a carry-over bug.
static void legacy(const char *file) {
    CHECK(state_load(file));
    inspect((Expected){stage,0,0,ram8(0x157c),0});
    old_loads++;
}

static void check_history(int slot) {
    char stamp[64];
    CHECK(history_read(slot,stamp,sizeof stamp)==1 && stamp[0]);
    CHECK(history_load(slot));
    inspect(slots[slot]);
    history++;rotated+=slot!=0;
}

static void cross(const char *file) {
    frame=0;
    legacy(file);
    names_start(NULL);ui_map_reset();ui_pointer_cancel();ui_begin_targets("map cursor");
    const int cleared=trial==REVISIT,limit=ram16(0x1655);
    const int start=cleared?0:limit-(trial==SAFE_NOON);
    const int loss=trial!=SAFE_NOON && initial>0;
    CHECK(limit>=3 && limit<=7);
    g_wram[0x1571]=11;g_wram[0x1572]=59;g_wram[0x1573]=0;
    g_wram[0x1657]=start;g_wram[0x1658]=0;
    g_wram[0x157c]=initial;g_wram[0x1723+stage]=cleared;
    inspect((Expected){stage,cleared,start,initial,0});
    for(;frame<500 && ram16(0x1657)==start;frame++) {
        int16_t audio[4096];
        g_joy[0]=0;g_ppu_skip_render=1;
        ui_begin_tick(0,1);run_frame();ui_end_frame();names_frame();
        CHECK(!cpu.stp);
        while(apu_take_samples(audio,2048)){}
    }
    CHECK(frame>0 && frame<500 && ram8(0x1571)==12 && ram8(0x1572)==0);
    Expected end={stage,cleared,start+1,initial-loss,loss};
    inspect(end);
    debited+=loss;
    blocked+=trial!=SAFE_NOON && initial==0;
    hit_zero+=loss && end.score==0;

    // Interleave tagged and untagged files. Starting at zero and reaching
    // zero can produce identical score and day fields but different losses.
    CHECK(state_save("direct.state"));
    CHECK(history_save());
    for(int i=STATE_SLOTS-1;i>0;i--)slots[i]=slots[i-1];
    slots[0]=end;
    legacy(file);
    CHECK(state_load("direct.state"));
    inspect(end);directs++;
    legacy(file);
    check_history(0);
    cases++;
    if(cases%STATE_SLOTS==0)
        for(int i=STATE_SLOTS-1;i>0;i--)check_history(i);
}

int __wrap_headless_run(const Options *o) {
    const int scores[]={0,1,2,50,100};
    CHECK(o->no_mods && o->no_sram && getenv("STAGES"));
    for(stage=0;stage<29;stage++) {
        char file[1536];
        int len=snprintf(file,sizeof file,"%s/field_%02d.state",getenv("STAGES"),stage);
        CHECK(len>0 && (size_t)len<sizeof file);
        for(trial=SAFE_NOON;trial<=REVISIT;trial++)
            for(unsigned i=0;i<SDL_arraysize(scores);i++) {
                initial=scores[i];
                cross(file);
            }
    }
    CHECK(cases==435 && debited==232 && blocked==58 && hit_zero==58);
    CHECK(old_loads==3*cases && directs==cases && history-rotated==cases && rotated==348);
    printf("PASS %u native noons on 29 stages. 145 safe, %u debits (%u reached zero), %u held at zero.\n",
           cases,debited,hit_zero,blocked);
    printf("PASS %u legacy, %u direct and %u history restores (%u rotated). Tracker reads left WRAM unchanged.\n",
           old_loads,directs,history,rotated);
    return 0;
}
