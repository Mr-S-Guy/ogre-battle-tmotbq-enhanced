// Native ending branch sweep. Only selector prerequisites change in the
// regular cases. The independently reached bonus ending needs no changes.
// Compile the actual PPU in this translation unit to inspect the live
// background signatures without adding any probe to production code.
#define __wrap_headless_run other_campaign
#include "hd38_campaign.c"
#undef __wrap_headless_run
#include "video/ppu.c"

static int castle,variant=-1;
static int observe_ending(void) {
    if(cpu.pc==0xc984){
        assert(!castle);
        castle=frame;
        variant=cpu.a&255;
        assert(variant==(goal<7?0:goal==7||goal==8||goal==12?1:2));
    }else if(goal!=12){
        return branch_event();
    }else if(cpu.pc==0xb932){
        assert(!selected && ram8(0x15fc)==29);
        selected=frame;
    }else if(cpu.pc==0xc132 && selected && !story) {
        story=cpu.x;
        assert(story==0xbd3b && ram8(0x1668)==12);
    }else if(cpu.pc==0xc832) credits=frame;
    return 0;
}

static unsigned hash_center(unsigned h) {
    for(int i=0;i<256*224;i++)h=(h^g_framebuf[i])*16777619u;
    return h;
}

int __wrap_headless_run(const Options *o) {
    assert(o->no_mods && o->no_sram && o->load_state && getenv("ENDING"));
    setbuf(stdout,NULL);
    goal=atoi(getenv("ENDING"));
    assert(goal>=0 && goal<=12);
    wide_capture=1;
    ui_change_margin(71);
    observe(0xB932,observe_ending);
    observe(0xC132,observe_ending);
    observe(0xC984,observe_ending);
    observe(0xC832,observe_ending);
    int checks[2]={0},black[2]={0};
    unsigned hash=2166136261u;
    int drawn=0,story_draws=0;
    while(frame<51000){
        int draw=frame%(castle && (!credits || frame<credits+100)?10:100)==0;
        if(getenv("HD47_SWITCH"))ui_change_margin((frame/37)%2?0:71);
        tick(frame%20==0?CONFIRM:0,draw);
        if(draw){
            drawn++;
            if(wide_rows)story_draws++;
            if(bgmode==1 && bgsc[0]==0x52 && bgsc[1]==0x5a && bgnba[0]>=3 && bgnba[0]<=4 && !wide_rows){
                int layer=bgnba[0]==3;
                int lit=0;
                for(int y=0;y<224;y++)for(int x=0;x<256;x++)lit+=!!(g_framebuf[y*256+x]&0xffffff);
                if(lit>30000){
                    // The gold palette selects the second BG2 tile page.
                    // Only the bottom 32 visible rows of that page flip.
                    assert(variant>=0 && ((bgvofs[1]&256)==0)==(variant==1));
                    int left=0,right=0;
                    for(int y=0;y<224;y++)for(int x=0;x<71;x++){
                        left+=!!(wide_pixels[y][255-x]&0xffffff);
                        right+=!!(wide_pixels[y][x]&0xffffff);
                    }
                    checks[layer]++;
                    if(left<7000||right<7000)black[layer]++;
                    if(getenv("SNAPSHOTS") && checks[layer]==8){
                        char file[64];snprintf(file,sizeof file,"%s%02d.state",layer?"credits":"castle",goal);
                        assert(state_save(file));
                    }
                    hash=hash_center(hash);
                }
            }
        }
        if(credits && page==GUIDE_RESULTS)break;
    }
    printf("Ending %02d script %04X palette %d selector %d castle %d credits %d results %d. Samples %d map %d epilogue %d roll %d. Dark edges %d/%d. Center %08x.\n",
          goal,story,variant,selected,castle,credits,frame,drawn,story_draws,checks[0],checks[1],black[0],black[1],hash);
    assert(selected && story && castle>selected && credits>castle && page==GUIDE_RESULTS);
    assert(checks[0]>=8 && checks[1]>=8);
    if(!getenv("BASELINE"))assert(!black[0] && !black[1]);
    return 0;
}
