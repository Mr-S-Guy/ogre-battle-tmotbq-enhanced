// HD48 checkpoint series. Based on hd38_sweep.c. Check all 29 fields,
// 29 fights, 28 world and 28 native save windows plus opening and ending.
// Each pass rotates longer interaction windows among short restore checks.
// Only the separately run hd40_full campaign carries state between levels.
// Resume real checkpoints created by hd38_campaign in chronological order.
// Each seed is a checkpoint stress sweep. The state at the end of one window
// is deliberately replaced by the next saved checkpoint. No game data bundled.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/snes.h"
#include "core/hdtext.h"
#include "core/wide.h"
#include "platform/platform.h"
#include "platform/savestate.h"
#include "game/wram.h"
#include "game/guide_page.h"
#include "ui/ui.h"
#include "game/names.h"
extern void run_frame(void);
static unsigned rng,seed,fields,combats,worlds,saves,loads,reloads,ticks,draws,changes;
static unsigned long long audio;
static unsigned roll(void) {
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return rng;
}
static unsigned flags(void) {
    unsigned mask=0;
    for(int i=0;i<29;i++) if(ram8(0x1723+i)) mask|=1u<<i;
    return mask;
}
static void open_state(const char *path) {
    if(!state_load(path)) { fprintf(stderr,"Cannot open %s\n",path); abort(); }
    ui_map_reset();ui_pointer_cancel();ui_begin_targets(NULL);
    g_joy[0]=0;
}
static char nick[ARMY_SIZE][NICK_MAX+1];
static unsigned original[ARMY_SIZE];
static unsigned edits,blocked,restored,reads,full,wide_changes,active_input,lengths,rates;
static void verify_aliases(void) {
    for(int i=1;i<ARMY_SIZE;i++)if(original[i]){
        assert(ram16(0xc7e + 2*i)==original[i] && names_allowed(i));
        for(int j=0;j<=NICK_MAX;j++){
            uint8_t c=0;
            int ok=names_try(i*NICK_STRIDE+j,&c);
            assert(ok==(nick[i][0]!=0));
            if(!ok)break;
            assert(c==(unsigned char)nick[i][j]);
            if(!c)break;
        }
        reads++;
    }
}
static void aliases(void) {
    static const char allowed[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/-=!?&+%,.:";
    memset(original,0,sizeof original);
    for(int i=0;i<ARMY_SIZE;i++){
        if(!ram8(0x7ba+i)) continue;
        if(!names_allowed(i)) { assert(!names_set(i,"X")); blocked++;continue; }
        char *a=nick[i]; original[i]=ram16(0xc7e + 2*i);
        int n=1+roll()%NICK_MAX;
        for(int j=0;j<n;j++)a[j]=(j && j+1<n && !(roll()%9))?' ':allowed[roll()%(sizeof allowed-1)];
        a[n]=0;
        if(i==2 || i==3)strcpy(a,"TWINS");
        // A spelling identical to the original is a request to remove the alias.
        const unsigned char *native=g_rom+0x88000+(original[i]&32767);
        size_t len=strlen(a);
        if(!memcmp(native,a,len) && (native[len]<32 || native[len]>126))
            a[0]=a[0]=='Z'?'Q':'Z';
        lengths|=1u<<(len-1);
        assert(names_set(i,a)); edits++;
        if(!(roll()%11)){assert(names_set(i,""));a[0]=0;restored++;}
        else assert(!names_set(i,"123456789") && !names_set(i," Z"));
    }
    verify_aliases();
}
static void visit(const char *tag,int stage,unsigned expected) {
    char path[2048];
    assert(snprintf(path,sizeof path,"%s/%s_%02d.state",getenv("CHECKPOINTS"),tag,stage)<(int)sizeof path);
    open_state(path);
    loads++;
    int map=!strcmp(tag,"field"),fight=!strcmp(tag,"combat"),world=!strcmp(tag,"world");
    int save=!strcmp(tag,"save"),result=!strcmp(tag,"final");
    if(expected!=~0u && expected!=flags()) {
        fprintf(stderr,"%s stage %d flags %08x expected %08x\n",tag,stage,flags(),expected);
        abort();
    }
    if(map || fight) assert(ram8(0x15fc)==stage);
    fields+=map;combats+=fight;worlds+=world;saves+=save;
    if(map)aliases();
    static const int margins[]={0,1,16,22,48,71,92,116,128};
    static const unsigned pad[]={0x80,0x8000,0x40,0x4000,0x1000,0x2000,0x20,0x10,0x800,0x400,0x200,0x100,0x500,0xa00,0x180,0x480,0x8080};
    int margin=margins[roll()%9],rate=map||fight?1+roll()%4:1;
    if(map||fight)rates|=1u<<(rate-1);
    int kind=roll()%12,dx=(int)(roll()%513)-256,dy=(int)(roll()%513)-256;
    const int chosen=pad[roll()%(sizeof pad/sizeof *pad)];
    int active=0,last=-1;
    // Rotate long windows so every checkpoint receives them across 500 seeds.
    // Short windows run an input batch plus a release. Long ones draw both
    // before and after the display change and include natural input repeats.
    int deep=(seed+loads)%10==0;
    full+=deep;
    int n=deep?(map?36:fight||save||world?16:28):rate*2;
    int start_x=ram16(0x14de),start_y=ram16(0x14e0);
    g_hd_text=roll()&1;ui_change_margin(margin);
    apu_playback(rate,roll()%101,roll()%101);
    for(int t=0;t<n;t+=rate) {
        if(t>=n/2 && t<n/2+rate) { ui_change_margin(margin?0:71); g_hd_text=!g_hd_text; wide_changes++; }
        ui_pan_x=ui_pan_y=0;
        unsigned input=0;
        int x=(int)(roll()%(256+ui_margin*2))-ui_margin,y=roll()%224;
        if((deep?(t>=4 && t<n-3):t==0) && !result) {
            active_input++;
            switch(kind) {
            case 0: case 1: case 2:
                ui_pan_x=t<n/2?dx:-dx;ui_pan_y=t<n/2?dy:-dy; break;
            case 3: case 4: ui_mouse_move(x,y);
                if((roll()&3)==0)ui_mouse_click(x,y,1+roll()%3);
                break;
            case 5: ui_mouse_move(x,y);ui_mouse_wheel((roll()&1)?1:-1);break;
            case 6: ui_mouse_move((roll()&1)?-ui_margin:255+ui_margin,y);break;
            case 7: input=chosen;break;
            case 8: input=t<n/2?chosen:0x8000;break;
            case 9: input=t<n/2?0x80:0x8000;break;
            case 10: if(t<n/2)ui_mouse_move(x,y);else ui_pointer_cancel();break;
            default: input=pad[roll()%(sizeof pad/sizeof *pad)];break;
            }
        }
        for(int s=0;s<rate && t+s<n;s++) {
            ui_begin_tick(s,rate);g_joy[0]=input;
            g_ppu_skip_render=!(t+s==n-1 || (deep && t+s==n/2-1));
            run_frame();ticks++;draws+=!g_ppu_skip_render;
            int16_t buffer[4096];int got;
            while((got=apu_take_samples(buffer,2048))>0)audio+=got;
            ui_end_frame();
            int p=guide_page(-1)&GUIDE_PAGE_MASK;
            if(p!=last && last>=0)changes++;
            last=p;
            assert(!cpu.stp && p<GUIDE_PAGE_COUNT);
            if(map && ui_map_active()) active=1;
            if(map && kind<=2 && stage!=0 && (ram16(0x14de)!=start_x || ram16(0x14e0)!=start_y)) {
                fprintf(stderr,"pan moved pointer %d case %u t %d\n",stage,seed,t+s);abort();
            }
        }
    }
    if(getenv("TRACE")) fprintf(stderr,"%u %s %02d page %d active %d flags %08x\n",seed,tag,stage,last,active,flags());
    if(map) { assert(active);verify_aliases(); }
    if(!strcmp(tag,"credits") || !strcmp(tag,"roll"))
        assert(game_in_ending() && (guide_page(-1)&GUIDE_ENDING));
    if(result) assert(last==GUIDE_RESULTS && game_in_ending() && flags()==0x1fffffff);
    if((map && (seed%29)==(unsigned)stage) || result) {
        uint32_t h=state_hash();
        assert(state_save(getenv("SCRATCH")));
        open_state(getenv("SCRATCH"));
        assert(state_hash()==h);
        if(map)verify_aliases();
        reloads++;
    }
}
int __wrap_headless_run(const Options *o) {
    assert(o->no_sram && o->no_mods && getenv("CHECKPOINTS") && getenv("SCRATCH") && getenv("FIRST") && getenv("COUNT"));
    unsigned first=atoi(getenv("FIRST")),count=atoi(getenv("COUNT"));
    wide_capture=1;
    for(seed=first;seed<first+count;seed++) {
        rng=(seed+1)*0x9e3779b9u;
        fields=combats=worlds=saves=loads=reloads=ticks=draws=changes=0;audio=0;
        edits=blocked=restored=reads=full=wide_changes=active_input=lengths=rates=0;
        unsigned bits=0;
        fprintf(stderr,"seed %u\n",seed);
        visit("opening",0,~0u);visit("title",0,~0u);visit("question",0,~0u);visit("tarot",0,~0u);
        for(int j=0;j<29;j++) {
            int i=j==28?24:j>=24?j+1:j;
            visit("field",i,bits);visit("combat",i,bits);
            bits|=1u<<i;
            if(i!=24){visit("save",i,bits);visit("world",i,bits);}
        }
        visit("story",24,bits);visit("credits",24,bits);visit("roll",24,bits);visit("final",24,bits);
        assert(fields==29 && combats==29 && worlds==28 && saves==28 && loads==122 && reloads==2 && audio);
        assert(lengths==255 && rates==15 && edits && blocked && restored && wide_changes==loads);
        assert(draws==loads+full && active_input>=121);
        printf("%u,PASS,%u,%u,%u,%u,%u,%u,%u,%u,%u,%llu,%08x,%u,%u,%u,%u,%u,%u,%u\n",seed,fields,combats,worlds,saves,loads,reloads,ticks,draws,changes,audio,flags(),edits,blocked,restored,reads,full,wide_changes,active_input);
        fflush(stdout);
    }
    return 0;
}
