// One game process with no checkpoint loads, cold boot through results.
// Uses the combat and gate fixtures from hd38_campaign, including stage 4.
// Title through stage 0 is entirely mouse-controlled at 1x. Later stages
// run the original per-tick inputs and exercise independently configured
// sound clocks. No user preference file is modified.
#define SDL_MAIN_HANDLED
#define __wrap_headless_run hd38_branch_runner
#include "hd38_campaign.c"
#undef __wrap_headless_run
#include "core/hdtext.h"
#include "platform/pad_guide.h"
#include "platform/display_hint.h"
#include "platform/paths.h"
#include "game/name_session.h"
#include "platform/pause_menu.h"
extern void __real_run_frame(void);
static unsigned clocks[5],outro,normal;
static int map_rate,battle_rate;
void __wrap_run_frame(void) {
    int scene=pm_scene();
    int rate=1;
    if(frame>=84000) {
        if(scene==1)rate=map_rate;
        if(scene==2)rate=battle_rate;
    }
    if(game_in_ending()) {
        assert(!scene && rate==1);outro++;
    } else if(!scene)normal++;
    clocks[rate]++;
    apu_playback(rate,frame%30000<15000?100:55,frame%10000<2500?0:90);
    __real_run_frame();
}
int __wrap_headless_run(const Options *o) {
    setbuf(stdout,NULL);
    assert(o->no_sram && o->no_mods && !o->load_state && getenv("RATES"));
    map_rate=atoi(getenv("RATES"))/10;battle_rate=atoi(getenv("RATES"))%10;
    assert(map_rate>0 && map_rate<=4 && battle_rate>0 && battle_rate<=4);
    tutorial(o);
    campaign(0);
    campaign(1);
    assert(wins==28 && completed()==0x1fffffff && page==GUIDE_RESULTS && outro>11000);
    assert(clocks[battle_rate] && clocks[map_rate]);
    printf("PASS cold boot through 29 stages and results, no loads, map %dx combat %dx audio. %d ticks, %u ending ticks at 1x.\n",map_rate,battle_rate,frame,outro);
    printf("Clock ticks by multiplier %u %u %u %u.\n",clocks[1],clocks[2],clocks[3],clocks[4]);
    return 0;
}
