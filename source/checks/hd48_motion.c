// Compare complete rendered buffers for consecutive frames of live scenes.
// Analysis stays in memory, including the side margins prepared when hidden.
#define SDL_MAIN_HANDLED
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform/platform.h"
#include "platform/savestate.h"
#include "core/snes.h"
#include "core/wide.h"
#include "game/wram.h"
#include "game/guide_page.h"
#include "game/names.h"
#include "ui/ui.h"
extern void run_frame(void);
static int mismatch,rechecked,spill,verifying,last;
static int t,seq,frames,ticks,windows,switches,clock_changes,flags,clock_frames;
static int changed,dark,ending_side;
static char label[64];
static FILE *ref;
#define CHECK(c) do { if(!(c)) {fprintf(stderr,"FAIL %s frame %d line %d %s\n",label,t,__LINE__,#c); exit(1);} }while(0)
typedef struct {
    unsigned hash[4],lit[3],sum[3];
    int width,mode,hud,clock;
} Result;
static Result displayed[512];
static unsigned hash(const void *buf,size_t size){
    const unsigned char *p=buf;
    unsigned h=2166136261u;
    for(size_t i=0;i<size;i+=4) {
        unsigned v; memcpy(&v,p+i,4);
        h=(h^v)*16777619u;
    }
    return h;
}
static void inspect(int id,const uint32_t *px,int n,int pitch,Result *r) {
    unsigned h=2166136261u,light=0,lit=0;
    for(int y=0;y<224;y++,px+=pitch)for(int x=0;x<n;x++) {
        uint32_t v=px[x];
        h=(h^v)*16777619u;
        lit+=!!(v&0xffffff);
        light+=(v&255)+((v>>8)&255)+((v>>16)&255);
    }
    r->hash[id]=h;r->lit[id]=lit;r->sum[id]=light/(n*224);
}
static void view(Result *out) {
    *out=(Result){0};
    inspect(0,wide_center(),256,256,out);
    inspect(1,&wide_pixels[0][128],128,256,out);
    inspect(2,&wide_pixels[0][0],128,256,out);
    out->hash[3]=hash(g_wram,sizeof g_wram);
    out->width=ui_margin;out->mode=wide_rows;out->hud=wide_stage_hud;
    out->clock=ram8(0x1571)*60+ram8(0x1572);
    if(verifying) {
        CHECK(!memcmp(out,&displayed[t],sizeof *out));
        rechecked++;
        return;
    }
    if(REFERENCE) CHECK(fwrite(out,sizeof *out,1,ref)==1);
    else {
        Result prev;CHECK(fread(&prev,sizeof prev,1,ref)==1);
        displayed[t]=*out;
        if(memcmp(&prev,out,sizeof *out)) {
            CHECK(prev.hash[3]==out->hash[3] && prev.clock==out->clock && prev.width==out->width);
            // An early visible scanline rendered by a hidden tick used
            // to leave stale pixels. Any other change is unexpected.
            CHECK(spill>0 && spill<=224);
            last=t;
            if(mismatch<32)fprintf(stderr,"Frame %s %d center %08x/%08x left %08x/%08x right %08x/%08x work RAM %08x/%08x\n",label,t,prev.hash[0],out->hash[0],prev.hash[1],out->hash[1],prev.hash[2],out->hash[2],prev.hash[3],out->hash[3]);
            mismatch++;
        }
    }
    frames++;
}
static void continuity(const Result *a,const Result *b,const Result *c) {
    windows++;
    changed+=memcmp(a->hash,b->hash,3*sizeof(unsigned))!=0 || memcmp(b->hash,c->hash,3*sizeof(unsigned))!=0;
    for(int i=0;i<3;i++) {
        int drop=(a->lit[i]>7000 && b->lit[i]<100 && c->lit[i]>7000);
        int flash=b->sum[i]>690 && a->sum[i]<290 && c->sum[i]<290;
        int black=b->sum[i]<5 && a->sum[i]>110 && c->sum[i]>110;
        if(!drop&&!flash&&!black)continue;
        flags++;
        if(flags<=16)fprintf(stderr,"REVIEW %s frame %d panel %d average light %u/%u/%u visible %u/%u/%u\n",label,t-1,i,a->sum[i],b->sum[i],c->sum[i],a->lit[i],b->lit[i],c->lit[i]);
    }
}
static void run(const char *fn,int n,int kind,int h) {
    t=0;CHECK(n>=0 && n<=510);CHECK(state_load(fn));names_start(NULL);ui_map_reset();ui_pointer_cancel();
    ui_begin_targets(kind==1?"map cursor":NULL);
    ui_change_margin(71);
    // Apply clock inputs only in memory and let the native clock cross over.
    if(kind==1) {g_wram[0x1571]=h;g_wram[0x1572]=59;g_wram[0x1573]=0;}
    Result rows[3];
    int crossed=0,active=0;
    if(!verifying)last=-1;
    for(t=0;t<n+2;t++) {
        int16_t pcm[4096];
        int w=(int[]){71,0,128,21,0,71}[(t/7)%6];
        if(w!=ui_margin) {ui_change_margin(w);if(!verifying)switches++;}
        int speed=1+(t/11+seq)%4;
        apu_playback(speed,100,100);spill=0;
        for(int s=0;s<speed;s++) {
            ui_begin_tick(s,speed);g_ppu_skip_render=!verifying && s+1<speed;
            g_joy[0]=0;
            if(kind==2)ui_pan_x=t%22<11?-256:256;
            if(kind==3)g_joy[0]=t%24<12?0x100:0x200;
            if(kind==4)g_joy[0]=t%16==4?0x80:0;
            run_frame();ui_end_frame();CHECK(!cpu.stp);if(!verifying)ticks++;
            if(s+2==speed)spill=g_vcounter;
            if(kind==1 && ram8(0x1571)==(h+1)%24)crossed=1;
        }
        while(apu_take_samples(pcm,2048)){}
        Result *r=rows+t%3;
        view(r);
        if(verifying)continue;
        if(kind==1) {
            CHECK(r->mode==224 && r->hud);
            if(r->width) CHECK(r->lit[1]>5000 && r->lit[2]>5000);
            clock_frames++;
        }
        if(kind==5 && r->width && r->lit[0]>30000) {
            CHECK(r->lit[1]>7000 && r->lit[2]>7000);ending_side++;
        }
        if(t>=2)continuity(rows+(t+1)%3,rows+(t+2)%3,r);
        if(r->lit[0])active++;
    }
    if(verifying)return;
    if(last>=0) {
        // Replay the affected clip including its last difference. This
        // oracle renders every hidden tick at the identical input cadence.
        verifying=1;run(fn,n,kind,h);verifying=0;
    }
    if(kind==1){CHECK(crossed);clock_changes++;}
    if(!active)dark++;
    seq++;
}
int __wrap_headless_run(const Options *o) {
    CHECK(o->no_sram && o->no_mods);
    ref=fopen("motion.bin",REFERENCE?"wb":"rb");CHECK(ref);wide_capture=1;
    char fn[1536];int n,kind,h;
    while(scanf("%1535s %63s %d %d %d",fn,label,&n,&kind,&h)==5)run(fn,n,kind,h);
    CHECK(seq>0 && (REFERENCE || fgetc(ref)==EOF));CHECK(!fclose(ref));
    printf("%d clips, %d ticks, %d displayed frames, %d consecutive three-frame checks (%d with changed pixels), %d width changes.\n",seq,ticks,frames,windows,changed,switches);
    printf("%d native hour changes, %d clock frames. %d lit widescreen epilogue and credits frames. %d all-dark clips, %d flagged frame regions.\n",clock_changes,clock_frames,ending_side,dark,flags);
    CHECK(flags==0 && dark==0 && clock_changes==58 && ending_side && changed>=5000);
    if(!REFERENCE){
        printf("PASS %d pictures changed after DMA spill, %d pictures rechecked with every hidden tick drawn. No unaccounted picture, HUD or work RAM differences.\n",mismatch,rechecked);
        puts("PASS center and both margins checked for single-frame blackout or whiteout candidates.");
    }
    return 0;
}
