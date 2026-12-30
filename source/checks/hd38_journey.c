// HD38 test only. Each invocation starts a new process at power-on. No state
// input, shipped game edits, SRAM saves or game assets. Use an isolated --user.
// The game's built-in FIRESEAL option opens Dragon's Haven. As in late_states.py,
// mark the two boss slots absent to reach the ending after an ordinary combat.
// Each run executes every game/CPU/audio frame. Only selected frames are drawn.
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <assert.h>
#include "core/snes.h"
#include "core/hooks.h"
#include "core/wide.h"
#include "core/hdtext.h"
#include "game/guide_page.h"
#include "game/name_session.h"
#include "game/wram.h"
#include "platform/platform.h"
#include "platform/savestate.h"
#include "ui/ui.h"
extern void run_frame(void);
extern const char *ui_owner;
static int step,scene,credits;
static int record_ending(void) { if(!scene)scene=step;return 0; }
static int record_credits(void) { if(!credits)credits=step;return 0; }
static void click(int x,int y) {
    ui_mouse_move(x,y);ui_mouse_click(x,y,UI_CLICK_LEFT);
}
static int restore(const char *file) {
    unsigned before=state_hash();
    if(!state_save(file) || !state_load(file) || state_hash()!=before)return 0;
    ui_map_reset();ui_pointer_cancel();ui_begin_targets(NULL);
    return 1;
}
static int advance(int p) {
    return p==GUIDE_MESSAGE || p==GUIDE_CLOSE || p==GUIDE_NEXT ||
        p==GUIDE_TERRAIN || p==GUIDE_YESNO || p==GUIDE_LIST || ui_dialog_active();
}
int __wrap_headless_run(const Options *o) {
    assert(o->no_sram && o->no_mods && !o->load_state && getenv("CASE") && getenv("SCRATCH"));
    const int id=atoi(getenv("CASE")),trace=!!getenv("TRACE");
    const unsigned seed=(id*2654435761u)^0x28519486u;
    const int delay=(seed>>27), interval=14+(seed%12),phase=(seed>>9)%9;
    const int typing=(id>>6)&3, tilt=1+((seed>>16)&255);
    const int wide=(id>>8)&1;
    const int margins[]={22,48,71,92,116};
    int margin=margins[(seed>>8)%5];
    int done=0,world=0,fight=0,battle=0,nq=0,sawname=0,saves=0,draws=0,pan=0,acts=0;
    unsigned answers=0;
    unsigned long long pcm=0;
    int old=-1,qf=0,start=0,staged=0;
    wide_capture=1;ui_change_margin(wide?margin:0);g_hd_text=(id>>9)&1;
    for(int m=0;m<2;m++)for(int x=0;x<2;x++) {
        unsigned k=HOOK_KEY(5,0xc132,m,x),k2=HOOK_KEY(5,0xc897,m,x);
        assert(!hook_find(k) && !hook_find(k2));
        hook_register(k,record_ending,"ending start");hook_register(k2,record_credits,"credits start");
    }
    int progress=0;
    for(step=0;step<39000;step++) {
        int f=step-delay,pg=guide_page(-1)&255;
        if(pg!=old && trace && (f<8700 || pg==GUIDE_RESULTS))
          fprintf(stderr,"step %d pg %d %s flags %x sel %d count %d\n",f,pg,ui_owner,ram8(0x126e),ram8(0x26),ram8(0x1272));
        if(pg==GUIDE_QUESTION && old!=pg) {qf=step;++nq;}
        if(pg!=old && old==GUIDE_QUESTION)answers=(answers<<3)|(ram8(0x1271)&7);
        old=pg;
        if(pg==GUIDE_NEW_NAME)sawname=1;
        if(pg==GUIDE_WORLD)world=1;
        if(!scene && ram8(0xca)==7 && ram8(0xcb)==4)fight++;
        if(pg==GUIDE_PLAY && ui_map_active() && ram8(0x15fc)==29) {
            if(!battle)battle=step;
            progress++;
        }
        if(pg==GUIDE_RESULTS && scene && credits && !done) done=step;
        if(done && step>done+12)break;
        ui_pan_x=ui_pan_y=0;g_joy[0]=0;
        if(f>=1200 && f<=1230)g_joy[0]=0x1000;
        if(f>=1260 && f<=1713 && f%30<4)g_joy[0]=128;
        if(f>=1760&&f<=1840&&!((f-1760)%10)) {
            static const int keys[][2]={{140,92},{188,92},{172,108},{116,92},{188,108},{116,92},{52,92},{68,108},{188,140}};
            int n=(f-1760)/10;
            if(!typing)click(keys[n][0],keys[n][1]);
            else if(!n)name_type(typing==1?"FIRESEAL\n":typing==2?"fireseal\n":"FIER\b\bRESEAL\n");
        }
        if(f==1900)click(60,191);
        if(f>=2100 && f<7060 && f%30<4 && pg!=GUIDE_WORLD_MENU)g_joy[0]=128;
        if(pg==GUIDE_QUESTION && nq<=6 && ((id>>(nq-1))&1) && step-qf<4)
            g_joy[0]=0x0400;
        if(f>=7530 && f<=7533)g_joy[0]=0x8000;
        if(f>=7800 && f<=7803)g_joy[0]=128;
        if(f>=8300 && !scene && ram8(0x15fc)==29) {
            if(!staged)staged=step;
            g_wram[0xefe]=255;g_wram[0xeff]=255;
        }
        if(f>=8500 && advance(pg) && (step+phase)%interval<3)g_joy[0]|=128;
        if(battle && pg==GUIDE_PLAY && ui_map_active() && step-battle<190) {
            int q=(step-battle)/47;
            ui_pan_x=q==0?-tilt:q==2?tilt:0;
            ui_pan_y=q==1?-tilt:q==3?tilt:0;
            pan++;
        }
        if(f==6100 || f==8950 || f==9350 || f==13200 || f==15310 || f==18720) {
            ui_change_margin(ui_margin?0:margin);g_hd_text=!g_hd_text;
        }
        if(f==4900+phase || f==9140+phase || f==13560+phase || f==20100+phase) {
            if(!restore(getenv("SCRATCH"))) { fprintf(stderr,"restore failed %d at %d\n",id,step);return 3; }
            saves++;
        }
        if(credits && step-credits>40 && step-credits<7500 && (step+phase)%(223+interval)==0) {
            if(acts&1)g_joy[0]=(id&1)?0x8000:0x0080;
            else click((int)((seed+acts*17)%254)+1,5+(acts*9)%190);
            acts++;
        }
        if(f==0)start=step;
        g_ppu_skip_render=!((step%339)==phase || f==1767 || f==9000 || f==13150 || pg==GUIDE_RESULTS);
        draws+=!g_ppu_skip_render;
        run_frame();
        int16_t audio[4096];int n;while((n=apu_take_samples(audio,2048))>0)pcm+=n;
        ui_end_frame();
        if(cpu.stp || (step>10000 && !battle) || (step>23200 && !scene))break;
    }
    int pass=start==delay && !cpu.stp && sawname && nq==6 && world && battle && staged &&
        fight>30 && pan>40 && scene>battle && credits>scene && done>credits && ram8(0x1668)==12 && saves==4 && pcm>10000000;
    printf("%d,%s,%d,%d,%d,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%llu,%08x\n",id,pass?"PASS":"FAIL",
        delay,typing,nq,answers,wide,margin,tilt,interval,saves,battle,fight,scene,credits,done,step,draws,pcm,state_hash());
    if(!pass) fprintf(stderr,"id%d pg%d %s name%d world%d stage%d pan%d active%d t%d\n",id,guide_page(-1)&255,ui_owner,sawname,world,ram8(0x15fc),pan,progress,step);
    return pass?0:2;
}
