// Drive the game's real rollover from generated map checkpoints. In-game
// noon spans multiple frames before the day counter and reputation change.
#define SDL_MAIN_HANDLED
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snes.h"
#include "core/cpu.h"
#include "core/hooks.h"
#include "platform/pad_guide.h"
#include "platform/display_hint.h"
#include "platform/paths.h"
#include "platform/savestate.h"
#include "game/names.h"
#include "game/name_session.h"
#include "platform/platform.h"
#include "platform/pause_menu.h"

extern void run_frame(void);
enum { MIDNIGHT, SAFE_NOON, FIRST_LOSS, REVISIT, LATER_LOSS };
static int stage,trial,frame;
static unsigned samples,pending,processed,reloads;
static uint8_t before[sizeof g_wram];

#define CHECK(test) do { if(!(test)) { \
    fprintf(stderr,"FAIL map %d trial %d frame %d at %02d:%02d, day %d rep %d, line %d, %s\n", \
            stage,trial,frame,ram8(0x1571),ram8(0x1572),ram16(0x1657),ram8(0x157c),__LINE__,#test); \
    exit(1); \
} } while(0)

static void verify(int minutes) {
    MapDays d={.show=1};
    memcpy(before,g_wram,sizeof before);
    days_read(&d,GUIDE_PLAY);
    CHECK(!memcmp(before,g_wram,sizeof before));
    CHECK(d.active && d.show && d.cleared==(trial==REVISIT));
    CHECK(d.elapsed==ram16(0x1657) && d.limit==(trial==REVISIT ? 0 : ram16(0x1655)));
    if(d.minutes_to_noon!=minutes)
        fprintf(stderr,"Expected %d minutes, got %d\n",minutes,d.minutes_to_noon);
    CHECK(d.minutes_to_noon==minutes);
    samples++;
}

static void advance_frame(void) {
    int16_t audio[4096];
    g_joy[0]=0;g_ppu_skip_render=1;
    ui_begin_tick(0,1);run_frame();ui_end_frame();names_frame();
    CHECK(!cpu.stp);
    while(apu_take_samples(audio,2048)){}
}

// Load a state made at noon before the game applies the penalty. The
// temporary folder is isolated and deleted on exit by hd44_clock.sh.
static void replay_noon(int day) {
    static GuideCanvas card;
    PauseMenu m={.type=-1,.days={.show=1}};
    CHECK(state_load("pending.state"));
    CHECK(ram16(0x1657)==day && ram8(0x157c)==50);
    pm_toggle(&m,GUIDE_PLAY);
    CHECK(m.open && m.days.active && !m.days.minutes_to_noon);
    pm_day_paint(&m,&card);
    CHECK(!strcmp(card.lines[1].s,"1 Rep due now"));
    if(trial==LATER_LOSS)CHECK(!strcmp(card.lines[0].s,"3 Rep Lost to Time"));
    pm_toggle(&m,0);
    for(int i=0;i<200 && ram16(0x1657)==day;i++)advance_frame();
    CHECK(ram16(0x1657)==day+1 && ram8(0x157c)==49);
    pm_toggle(&m,GUIDE_PLAY);
    CHECK(m.open && m.days.active && m.days.show && m.days.elapsed==day+1);
    pm_day_paint(&m,&card);
    CHECK(!strcmp(card.lines[0].s,trial==LATER_LOSS?"4 Rep Lost to Time":"1 Rep Lost to Time"));
    CHECK(!strcmp(card.lines[1].s,"Lose 1 Rep in 24h"));
    pm_toggle(&m,0);
    reloads++;
}

static void cross(const char *file) {
    frame=0;
    CHECK(state_load(file));
    names_start(NULL);ui_map_reset();ui_pointer_cancel();ui_begin_targets("map cursor");
    int limit=ram16(0x1655),start=trial==REVISIT ? 0 : limit-(trial==SAFE_NOON);
    if(trial==LATER_LOSS || trial==MIDNIGHT)start+=3;
    CHECK(ram8(0x15fc)==stage && limit>=3 && limit<=7);
    g_wram[0x1571]=trial==MIDNIGHT?23:11;g_wram[0x1572]=59;g_wram[0x1573]=0;
    g_wram[0x1657]=start;g_wram[0x1658]=0;
    g_wram[0x157c]=50;g_wram[0x1723+stage]=trial==REVISIT;
    unsigned at_rollover=0,after=0;
    for(;frame<500;frame++) {
        int h=ram8(0x1571),m=ram8(0x1572),day=ram16(0x1657),rep=ram8(0x157c);
        if(trial==MIDNIGHT || trial==LATER_LOSS) {
            MapDays d={0};days_read(&d,GUIDE_PLAY);
            CHECK(d.lost==(day==start?3:4));
        }
        if(trial==MIDNIGHT) {
            CHECK(day==start && rep==50);
            if(h==23 && m==59){CHECK(!at_rollover);verify(721);}
            else if(h==0 && m==0){verify(720);at_rollover++;}
            else {CHECK(h==0 && m==1 && at_rollover);verify(719);return;}
        } else if(h==11 && m==59) {
            CHECK(!at_rollover && day==start && rep==50);
            verify(1);
        } else {
            CHECK(h==12 && m==0);
            if(day==start) {
                CHECK(!after && rep==50);
                verify(0);at_rollover++;pending++;
                if(((trial==FIRST_LOSS || trial==LATER_LOSS) && at_rollover==1) || (trial==REVISIT && at_rollover==5))
                    CHECK(state_save("pending.state"));
            } else {
                CHECK(at_rollover && day==start+1 && rep==(trial==SAFE_NOON?50:49));
                verify(1440);processed++;
                if(++after==8){
                    if(trial==FIRST_LOSS || trial==REVISIT || trial==LATER_LOSS)replay_noon(start);
                    return;
                }
            }
        }
        advance_frame();
    }
    CHECK(frame<500);
}

int __wrap_headless_run(const Options *o) {
    CHECK(o->no_mods && o->no_sram && getenv("STAGES"));
    for(stage=0;stage<29;stage++) {
        char file[1536];
        int len=snprintf(file,sizeof file,"%s/field_%02d.state",getenv("STAGES"),stage);
        CHECK(len>0 && (size_t)len<sizeof file);
        for(trial=MIDNIGHT;trial<=LATER_LOSS;trial++)cross(file);
    }
    printf("PASS 29 midnights, 29 last safe noons, 29 first penalties, 29 cleared map noons and 29 fourth penalties.\n");
    printf("PASS %u frame checks with unchanged game memory, including %u pending and %u processed noon frames.\n",
           samples,pending,processed);
    CHECK(reloads==87);
    printf("PASS %u temporary pending-noon save and load cycles, with the correct message before and after the loss.\n",reloads);
    return 0;
}
