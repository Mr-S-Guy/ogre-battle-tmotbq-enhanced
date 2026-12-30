// Exercise the native noon routine on copies of 29 battlefield checkpoints.
// The fixture clock, day count and clear bit are set before each trial. The
// game advances through noon and applies the penalty, with no score hooks.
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
#include "platform/pacing.h"

extern void run_frame(void);
static int stage,trial,rate;
static unsigned snapshots;
static GuideCanvas panel;
static uint8_t before[sizeof g_wram];

#define CHECK(test) do { if(!(test)) { \
    fprintf(stderr,"FAIL stage %d, trial %d, speed %dx, line %d, %s. Clock %02d:%02d, limit %d, day %d, rep %d.\n", \
            stage,trial,rate,__LINE__,#test,ram8(0x1571),ram8(0x1572),ram16(0x1655),ram16(0x1657),ram8(0x157c)); \
    exit(1); \
} } while(0)

static void snapshot(PauseMenu *m,int revisit,int limit,int day,int before_noon) {
    memcpy(before,g_wram,sizeof before);
    CHECK(!m->open);
    pm_toggle(m,GUIDE_PLAY); // calls days_read just as Esc does
    CHECK(m->open && m->days.active && m->days.cleared==revisit);
    CHECK(m->days.elapsed==day && m->days.limit==(revisit?0:limit));
    if(before_noon){
        CHECK(!m->days.show);
        pm_day_paint(m,&panel);
        CHECK(panel.count==2 && !strcmp(panel.lines[0].s,"Map Days Until Rep Loss"));
        CHECK(!strcmp(panel.lines[1].s,"*Click for Spoiler*"));
        pm_day_toggle(m);
    }
    CHECK(m->days.show);
    pm_day_paint(m,&panel);
    CHECK(panel.count==3 && !strcmp(panel.lines[2].s,"Click to Hide"));
    const int diff=day-(revisit?0:limit);
    const char *heading=panel.lines[0].s,*body=panel.lines[1].s;
    if(revisit && !diff)CHECK(!strcmp(heading,"Cleared Map"));
    if(diff<0){
        CHECK(diff==-1 && !strcmp(body,"1 Day Remaining"));
    } else if(!diff) {
        CHECK(revisit || !strcmp(heading,"Last Safe Day"));
        CHECK(m->days.minutes_to_noon==(before_noon?1:1440));
        CHECK(!strcmp(body,before_noon?"Lose 1 Rep in 1m":"Lose 1 Rep in 24h"));
    } else {
        char expected[64];
        snprintf(expected,sizeof expected,"%d Rep Lost to Time",diff);
        CHECK(!strcmp(heading,expected) && m->days.lost==diff);
        CHECK(!strcmp(body,before_noon?"Lose 1 Rep in 1m":"Lose 1 Rep in 24h"));
    }
    // Keep preference persistence tests separate and avoid disk writes.
    m->changed=0;
    pm_toggle(m,GUIDE_PLAY);
    CHECK(!m->open && !m->days.active && m->days.show);
    CHECK(!memcmp(before,g_wram,sizeof before));
    snapshots++;
}

int __wrap_headless_run(const Options *o){
    CHECK(o->no_mods && o->no_sram && getenv("STAGES") && getenv("RATE"));
    rate=atoi(getenv("RATE"));
    CHECK(rate>=1 && rate<=4);
    unsigned ticks=0;
    for(stage=0;stage<29;stage++){
        char state[1536];
        int len=snprintf(state,sizeof state,"%s/field_%02d.state",getenv("STAGES"),stage);
        CHECK(len>0 && (size_t)len<sizeof state);
        // Last safe noon, first and second late noons, first and second
        // noons with a cleared stage flag.
        for(trial=0;trial<5;trial++){
            CHECK(state_load(state));
            names_start(NULL);ui_map_reset();ui_pointer_cancel();ui_begin_targets("map cursor");
            int limit=ram16(0x1655),revisit=trial>=3;
            int elapsed=revisit?trial-3:limit+trial-1;
            CHECK(ram8(0x15fc)==stage && limit>=3 && limit<=7);
            g_wram[0x1571]=11;g_wram[0x1572]=59;g_wram[0x1573]=0;
            g_wram[0x1657]=elapsed;g_wram[0x1658]=0;
            g_wram[0x157c]=50;g_wram[0x1723+stage]=revisit;
            uint8_t settings[5];memcpy(settings,g_wram+0x1659,sizeof settings);
            Pacing pace={0};
            PauseMenu m={.open=1,.values={100,100,1,5-rate},.type=-1};
            pm_rate(&m,rate);
            CHECK(pm_scene()==1 && m.values[2]==rate && m.values[3]==5-rate);
            m.open=0;
            snapshot(&m,revisit,limit,elapsed,1);
            int f=0;
            while(f<500 && ram16(0x1657)==elapsed){
                int batch=pace_batch(&pace,m.values[2]);
                CHECK(batch==rate);
                apu_playback(batch,100,100);
                for(int j=0;j<batch;j++){
                    g_joy[0]=0;g_ppu_skip_render=(j+1<batch);
                    ui_begin_tick(j,batch);run_frame();ui_end_frame();
                    CHECK(!cpu.stp);names_frame();f++;
                }
                int16_t out[4096];while(apu_take_samples(out,2048)){}
            }
            ticks+=f;
            CHECK(f>0 && ram8(0x1571)==12 && ram8(0x1572)==0);
            CHECK(ram16(0x1655)==limit && ram16(0x1657)==elapsed+1);
            CHECK(ram8(0x157c)==(trial?49:50));
            CHECK(!memcmp(settings,g_wram+0x1659,sizeof settings));
            snapshot(&m,revisit,limit,elapsed+1,0);
        }
    }
    CHECK(snapshots==290);
    printf("PASS %dx, 29 stages, 145 native noon crossings, %u Esc snapshots, %u ticks. Original settings and snapshot memory guards passed.\n",rate,snapshots,ticks);
    return 0;
}
