// Run against a newly opened, quiet battlefield. In the native map overview
// the D-pad pans and selections are disabled. The R-button zoom must work
// with no assistance from the mouse even after loading the overview.
#define __wrap_headless_run choose_map
#include "hd29_campaign.c"
#undef __wrap_headless_run
static int page(void){return guide_page(-1)&GUIDE_PAGE_MASK;}
static void play(int duration,int button) {
    for(int i=0;i<duration;i++) {
        g_ppu_skip_render=i!=duration-1;
        ui_begin_tick(0,1);
        tick(i<15?button:0,0,0);
        assert(!cpu.stp);
    }
}
static void load(const char *s){
    assert(state_load(s));
    ui_map_reset();ui_pointer_cancel();ui_begin_targets(NULL);
    play(22,0);
}
int __wrap_headless_run(const Options *o) {
    assert(o->no_mods && o->no_sram && o->load_state && getenv("SCRATCH"));
    const char *snap=getenv("SCRATCH");
    wide_capture=1;
    for(int w=0;w<2;w++){
        ui_change_margin(w?71:0);
        for(int target=0;target<2;target++){
            load(o->load_state);
            if(target){
                for(int i=0;i<75 && page()!=GUIDE_TARGET;i++)play(24,0x80);
                play(30,0);
            }
            int p=target?GUIDE_TARGET:GUIDE_PLAY;
            assert(page()==p && ui_map_active() && !(guide_page(-1)&GUIDE_OVERVIEW));
            play(120,0x10);
            assert(page()==p && (guide_page(-1)&GUIDE_OVERVIEW) && ram16(0x14bb)>=384);
            assert(state_save(snap));
            for(int phase=0;phase<16;phase++) {
                load(snap);play(phase,0);
                assert(page()==p && (guide_page(-1)&GUIDE_OVERVIEW));
                int x=w && phase%2 ? (phase&2?-50:300) : 110;
                ui_mouse_move(x,100);
                ui_mouse_click(x,100,UI_CLICK_LEFT);
                play(140,0);
                if(page()!=p || !ui_map_active() || (guide_page(-1)&GUIDE_OVERVIEW) || ram16(0x14bb)>=384) {
                    fprintf(stderr,"width%d target%d phase%d scale%d\n",w,target,phase,ram16(0x14bb));
                    inspect(0,140);
                    return 2;
                }
            }
            for(int phase=0;phase<16;phase++) {
                load(snap);play(phase,0);
                play(1,0x10);play(144,0);
                if(page()!=p || !ui_map_active() || (guide_page(-1)&GUIDE_OVERVIEW)){
                    fprintf(stderr,"missed R width %d target %d phase %d\n",w,target,phase);
                    return 3;
                }
            }
            if(!target){
                load(snap);ui_mouse_click(140,100,UI_CLICK_RIGHT);play(140,0);
                play(20,0);assert(page()==GUIDE_MAP_MENU || page()==GUIDE_CHOOSE);
            }
            printf("PASS %s, margin %d, 16 click timings and 16 one-tick R taps from reloaded overview. No selection or movement committed.\n",target?"target":"field",ui_margin);
        }
    }
    return 0;
}
