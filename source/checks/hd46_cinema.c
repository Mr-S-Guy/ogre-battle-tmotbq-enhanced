// Read the PPU in the same TU for layer-by-layer comparison. No test
// hooks inside game code. The headless loop uses no inputs.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform/platform.h"
#include "platform/savestate.h"
#include "ui/ui.h"
#include "video/ppu.c"

extern void run_frame(void);
static int t,logos[3],titles[3],faces,seen[22],crossings,draws;
static long long matches;
#define CHECK(c) do {if(!(c)){fprintf(stderr,"FAIL tick %d line %d, %s\n",t,__LINE__,#c);exit(1);}}while(0)

static void step(int draw,int keys){
    int16_t sound[4096];
    g_ppu_skip_render=!draw;g_joy[0]=keys;run_frame();
    CHECK(!cpu.stp);while(apu_take_samples(sound,2048)){}
    ui_end_frame();
}

// At the moment a card is completely inside the center, compare the
// margin renderer to the actual 64x128 live VRAM image. Check all 22,
// including the last two entries in their on-screen order. Then test
// crossing into and out of the center at every pixel position.
static void face_check(int n,int origin) {
    static uint16_t live[128][64];
    memset(live,0,sizeof live);
    int old=bghofs[0];
    for(int y=0;y<128;++y){
        render_bg(0,4,48+y,0);
        for(int x=0;x<64;x++){
            int px=x+origin;
            if(lopq[0][px])live[y][x]=lcol[0][px]|0x8000;
        }
    }
    for(int from=-191;from<=383;from++){
        if(from>=0 && from<=192)continue;
        bghofs[0]=256+n*72-from;
        if(bghofs[0]>1900)continue;
        for(int y=0;y<128;y++){
            extend_cards(y+48);
            for(int u=0;u<64;u++){
                if((unsigned)(from+u)<256 || from+u< -128 || from+u>=384)continue;
                int x=(from+u)&255;
                int color=lopq[0][x]?(lcol[0][x]|0x8000):0;
                if(color!=live[y][u]){
                    fprintf(stderr,"Card %d origin %d x%d y%d native %04x extension %04x\n",n,from,u,y,live[y][u],color);
                    CHECK(0);
                }
                matches++;
            }
        }
        crossings++;
    }
    bghofs[0]=old;
    seen[n]=1;faces++;
}

static int lit(int side){
    int count=0;
    for(int y=0;y<224;y++)for(int x=0;x<128;x++)count+=!!(wide_pixels[y][128*side+x]&0xffffff);
    return count;
}

static void opening(void){
    for(t=0;t<25900;t++){
        int draw=t%28==0;
        step(draw,0);
        if(!draw || inidisp!=15)continue;
        int phase=bgsc[0]==2?0:bgsc[0]==0x59?1:bgsc[0]==0x10?2:-1;
        if(wide_rows==224 && phase>=0){
            int pixels=lit(0)+lit(1);
            if(obsel==3){
                // HD47 checks the bounded zoom and stars separately in hd47_ident.
                if (m7a==256 && m7d==256) CHECK(pixels<4096);
                logos[phase]++;
            }else if(obsel==0x62 && pixels>20000)titles[phase]++;
        }
        if(bgmode==9 && bgsc[0]==0x59 && bgsc[1]==0x4c && (ts&1)){
            for(int n=0;n<22;++n){
                int origin=256+72*n-(int)bghofs[0];
                if(!seen[n] && origin>=10 && origin<185)face_check(n,origin);
            }
            draws++;
        }
    }
    printf("PASS %d card faces checked against the complete live VRAM tiles. %d crossing positions, %lld margin pixels. %d story samples.\n",faces,crossings,matches,draws);
    CHECK(faces==22);
    for(int k=0;k<3;k++){
        printf("Sequence %d, %d logo and %d title samples.\n",k,logos[k],titles[k]);
        CHECK(logos[k]>=3 && titles[k]>=3);
    }
    puts("PASS opening and idle returns after story and character demo. Logo and sky routes recognized.");
}

static void transition(void){
    CHECK(state_load(getenv("STORY")));
    int frames[2]={0},last=-1,joins=0;
    static uint32_t bg[160][256];
    for(t=0;t<15000;t++){
        int draw=t>=7000;
        step(draw,t%20==0?0x80:0);
        if(!draw || inidisp!=15 || bgmode!=1 || bgsc[0]!=0x52 || bgsc[1]!=0x5a)continue;
        int k=bgnba[0]==3?1:0;
        if(lit(0)<4000 && lit(1)<4000 && last<0)continue;
        CHECK(lit(0)>14000 && lit(1)>14000);
        if(last<0)memcpy(bg,&wide_pixels[31],sizeof bg);
        CHECK(!memcmp(bg,&wide_pixels[31],sizeof bg));
        if(last==0&&k)joins++;
        last=k;frames[k]++;
        if(frames[1]>=140)break;
    }
    CHECK(frames[0]>100 && frames[1]==140 && joins==1);
    printf("PASS fixed skyline through %d consecutive epilogue frames and %d credit frames, including the text layer switch.\n",frames[0],frames[1]);
}
int __wrap_headless_run(const Options *o){
    setbuf(stdout,NULL);CHECK(o->no_mods&&o->no_sram);
    wide_capture=1;ui_change_margin(128);
    if(getenv("STORY"))transition();else opening();
    return 0;
}
