// Supplemental single-visit test. Set the clock to one minute before each
// noon and simulate other gains between charges. The game handles every
// debit and the state is saved, replaced with an old fixture and restored
// after each charge. Reuse the read-only checks from hd45_floor.c.
#define __wrap_headless_run old_floor_checks
#include "hd45_floor.c"
#undef __wrap_headless_run
static void tick(int confirm) {
    int16_t audio[4096];
    int page=guide_page(-1)&GUIDE_PAGE_MASK;
    g_joy[0]=confirm && frame%12==0 && page!=GUIDE_PLAY && page!=GUIDE_WAIT?0x80:0;
    g_ppu_skip_render=1;
    ui_begin_tick(0,1);run_frame();ui_end_frame();names_frame();
    CHECK(!cpu.stp);while(apu_take_samples(audio,2048)){}
}
int __wrap_headless_run(const Options *o){
    CHECK(o->no_mods && o->no_sram && getenv("STAGES"));
    stage=1;
    char file[1024];snprintf(file,sizeof file,"%s/field_%02d.state",getenv("STAGES"),stage);
    legacy(file);
    names_start(NULL);ui_map_reset();ui_pointer_cancel();ui_begin_targets("map cursor");
    int start=ram16(0x1655);
    g_wram[0x1657]=start;g_wram[0x1658]=0;
    const int scores[]={1,0,0,3,2,1,0,6};
    int actual=0;
    for(trial=0;trial<(int)SDL_arraysize(scores);trial++){
        initial=scores[trial];
        int day=start+trial;
        g_wram[0x1571]=11;g_wram[0x1572]=59;g_wram[0x1573]=0;
        g_wram[0x157c]=initial;
        inspect((Expected){stage,0,day,initial,actual});
        for(frame=0;frame<500 && ram16(0x1657)==day;frame++)tick(0);
        CHECK(frame<500);
        actual+=initial>0;
        Expected end={stage,0,day+1,initial-(initial>0),actual};
        inspect(end);CHECK(history_save());legacy(file);CHECK(history_load(0));inspect(end);
        for(frame=0;frame<1300 && ram8(0x1572)==0;frame++)tick(1);
        CHECK(frame<1300);
        inspect(end);
        printf("PASS Day %d, meter %d to %d, lost %d, saved and reloaded.\n",day+1,initial,end.score,actual);
    }
    return 0;
}
