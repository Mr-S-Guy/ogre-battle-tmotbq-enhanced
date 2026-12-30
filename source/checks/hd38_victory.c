// Alternate scenario from boot through the title after the credits. The
// standard movement and card route is from hd38_haven.c. This variant
// exercises different controls and reloads its own saves, with no game
// state writes, premade saves, roster or battle assists.
#define __wrap_headless_run plain_haven
#include "hd38_haven.c"
#undef __wrap_headless_run
#include "platform/savestate.h"
#include "core/hooks.h"
#include "core/hdtext.h"
#include "game/name_session.h"
static unsigned key,initial;
static int tick_now,story,credits;
static int see_story(void){ if(!story && cpu.x==0xBD3B && ram8(0x1723+29)==1)story=tick_now;return 0; }
static int see_credits(void){ if(!credits)credits=tick_now;return 0; }
static unsigned next_random(void) {
    key^=key<<13;key^=key>>17;key^=key<<5;return key;
}
static void vary(const Input *v,int radius) {
    Input q=*v;
    if(radius) {
        q.x+=(int)(next_random()%(2*radius+1))-radius;
        q.y+=(int)(next_random()%(2*radius+1))-radius;
    }
    send_input(&q);
}
static void reload(void) {
    const char *p=getenv("SCRATCH");
    uint32_t before=state_hash();
    assert(p && state_save(p) && state_load(p) && state_hash()==before);
    ui_map_reset();ui_pointer_cancel();ui_begin_targets(NULL);
}
static void observe(int pc,int (*fn)(void)){
    for(int i=0;i<4;i++) {
        unsigned h=HOOK_KEY(5,pc,i&1,i>>1);
        assert(!hook_find(h));
        hook_register(h,fn,"observe ending");
    }
}
int __wrap_headless_run(const Options *o) {
    assert(o->no_sram && o->no_mods && !o->load_state && getenv("CASE"));
    int id=atoi(getenv("CASE")),probe=!!getenv("TRACE");
    key=initial=(id+1u)*2654435761u;
    observe(0xc132,see_story);observe(0xc897,see_credits);
    int page=0,defeat=0,results=0,rendered=0,finished=0,questions=0,reloads=0,seen=0,castle=0;
    unsigned long long samples=0;
    int method=id%4,confirm=(id/4)%2,hold=4+(initial%27),end_wait=18+(initial>>8)%86;
    int interval=getenv("SHOW")?atoi(getenv("SHOW")):223+initial%173;
    int zoom[]={16,22,48,71,92,116};
    int margin=zoom[(id/8)%6],width=(id/48)%2;
    int choices=(id/96)%4,rate=1+((id/4)%4);
    int save1=3700+next_random()%1100,save2=10700+next_random()%430,
        save3=15600+next_random()%3000,save4=20600+next_random()%1900;
    int volume=1+next_random()%100;
    int j=(id%3)+1;
    int card=0,ready=0;
    const int deck[]={6,4,4,2};
    wide_capture=1;ui_change_margin(width?margin:0);g_hd_text=(id/2)&1;
    for(tick_now=0;tick_now<52000;tick_now++) {
        int f=tick_now,g=f-FIELD;
        if(f==1110 || f==3001 || f==5432 || f==7155 || f==FIELD+6312 || f==FIELD+9922 || f==FIELD+13995) {
            ui_change_margin(ui_margin?0:margin); g_hd_text=!g_hd_text;
        }
        if(f==9000)ui_change_margin(0);
        if(f==save1 || f==save2 || f==save3 || f==save4 ||
           (credits && f==credits+100+initial%9300)) {
            reload();reloads++;
        }
        if(f==9400)apu_playback(1,volume,(int)(initial%101));
        if(f==19910)apu_playback(rate,(id&1)?0:volume,(id&2)?0:100);
        if(f==25000)apu_playback(1,90,80);
        ui_begin_tick(0,1);
        ui_pan_x=ui_pan_y=0;
        g_joy[0]=intro(f);
        if(f>=1200+hold && f<=1230)g_joy[0]=0;
        for(int i=0;i<LEN(name);i++)if(f==name[i].f) {
            if(!method || i==LEN(name)-1)vary(&name[i],i==LEN(name)-1?1:j);
            else if(!i)name_type(method==1?"FIRESEAL\n":method==2?"fireseal\n":"FIER\b\bRESEAL\n");
        }
        if(g>=2000 && (g<4301 || g>=5700) && (g<10580 || page<49 || page>53) &&
           (page==GUIDE_MESSAGE || page==GUIDE_CLOSE || page==GUIDE_NEXT ||
            page==GUIDE_TERRAIN || page==GUIDE_YESNO || page==GUIDE_LIST ||
            ui_dialog_active()) && g%14<3)g_joy[0]|=A;
        for(int i=0;i<LEN(field);i++)if(g<10580 && g>=field[i].f && g<=field[i].end){
            int offset=(field[i].kind==LEFT || field[i].kind==HOVER) &&
                (g<500 || (g>=1040 && g<1500) || (g>=4410 && g<=4620) ||
                 (g>=5275 && g<=5405) || g>10500);
            vary(&field[i],offset?(choices?1:0):0);
        }
        // A faster audio clock setting changes the tick at which the game
        // finishes a sound. Wait for each actual menu before choosing a card.
        if(g>=10580 && !defeat && card<4 && g>=ready) {
            if(page==GUIDE_OPEN_BAR) {g_joy[0]|=A; ready=g+13;}
            if(page==GUIDE_BAR) {
                Input bar={g,g,LEFT,ram8(0x460)+7,118};
                vary(&bar,choices?1:0);ready=g+15;
            }
            if(page==GUIDE_DECK) {
                Input row={g,g,LEFT,65,34+13*deck[card]};
                vary(&row,choices?1:0);ready=g+20;
            }
            if(page==GUIDE_TAROT) {g_joy[0]|=A;ready=g+180;card++;}
        }
        if(credits && !results && f-credits>220 && f-credits<10000 &&
           (unsigned)(f-credits)%(201+initial%93)==0) {
            int x=next_random()%256,y=next_random()%224;
            if(next_random()&1)g_joy[0]=next_random()&1?A:B;
            else {ui_mouse_move(x,y);ui_mouse_click(x,y,(next_random()&1)?UI_CLICK_LEFT:UI_CLICK_RIGHT);}
        }
        if(results && f==results+end_wait) {
            if(confirm)g_joy[0]=A;
            else ui_mouse_click(24+next_random()%200,24+next_random()%160,UI_CLICK_LEFT);
        }
        if(results && f>results+160 && f<results+800 && (f-results)%25==0) {
            ui_mouse_move(128,100);ui_mouse_click(128,100,UI_CLICK_LEFT);
        }
        g_ppu_skip_render=(f%interval!=0 && f!=FIELD-1 && f!=24428 && page!=GUIDE_RESULTS);
        rendered+=!g_ppu_skip_render;
        run_frame();
        assert(!cpu.stp);
        int16_t buffer[4096];int n;
        while((n=apu_take_samples(buffer,2048))>0)samples+=n;
        ui_end_frame();
        int prev=page;page=guide_page(-1)&GUIDE_PAGE_MASK;
        if(probe && (page!=prev||f%1000==0))fprintf(stderr,"%d page %d stage %d hp %d\n",f,page,ram8(0x15fc),ram16(0x99a+200));
        if(page==GUIDE_QUESTION && page!=prev)questions++;
        if(page==GUIDE_NEW_NAME)seen=1;
        if(f==FIELD-1) {
            castle=ram8(0x15fc)==29 && ram16(0x99a+200)==158;
            if(!castle)break;
        }
        if(g>=0 && !defeat && !ram16(0x99a+200))defeat=f;
        if(credits && f>credits+100 && !results)assert(game_in_ending() && page!=GUIDE_COMBAT);
        if(!results && page==GUIDE_RESULTS) {
            assert(game_in_ending() && ram8(0x1668)==12 && ram8(0x1723+29)==1);
            results=f;
        }
        if(results && (page==GUIDE_TITLE_NEW||page==GUIDE_TITLE_BOTH)){finished=f;break;}
        if((!defeat && f>31500) || (!story && f>35000))break;
    }
    int pass=seen && questions>=6 && castle && defeat>20000 && story>defeat &&
        credits>story && results>credits && finished>results && reloads==5;
    printf("%d,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%llu,%08x\n",
        id,pass?"PASS":"FAIL",method,hold,margin,width,rate,volume,confirm,end_wait,questions,
        reloads,defeat,story,credits,results,finished,tick_now+1,rendered,samples,state_hash());
    if(!pass)fprintf(stderr,"Failed case %d page %d stage %d name %d castle %d hp %d\n",id,page,ram8(0x15fc),seen,castle,ram16(0x99a+200));
    return pass?0:2;
}
