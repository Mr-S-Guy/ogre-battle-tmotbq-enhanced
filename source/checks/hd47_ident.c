// Native opening, return from story, return from class showcase.
// Verify both margins against the installed first-page art and live OAM only.
#include <assert.h>
#include "video/ppu.c"
#include "game/names.h"
#include "platform/platform.h"
#include "platform/savestate.h"
void run_frame(void);
void __real_ppu_render_line(int);
typedef struct { unsigned frames,logo_frames,star_frames,logo,stars,max_d,hash; } Stats;
static Stats stats[3];
static int active=-1,seen,added,twinkles,fail;
static unsigned checked;
static uint32_t rgb(uint16_t c) {
    int b=inidisp&15;
    unsigned r=(c&31)*b/15,g=((c>>5)&31)*b/15,v=((c>>10)&31)*b/15;
    unsigned lo=(r<<16)|(g<<8)|v;
    return 0xff000000u|(lo<<3)|((lo>>2)&0x070707);
}
static int ident(void) {
    if(bgmode!=7 || obsel!=3 || (inidisp&128) || !(inidisp&15))return -1;
    if(bgsc[0]==2 && bgsc[1]==10)return 0;
    if(bgsc[0]==0x59 && bgsc[1]==0x4c)return 1;
    if(bgsc[0]==0x10 && bgsc[1]==0x14)return 2;
    return -1;
}
void __wrap_ppu_render_line(int line) {
    __real_ppu_render_line(line);
    if(g_ppu_skip_render || (unsigned)(line-1)>=224)return;
    int route=ident();
    if(route<0)return;
    Stats *s=&stats[route];
    if(line==1){
        active=route;
        added=twinkles=0;
        assert((tm==16 || tm==17) && !ts && !(tmw&tm) && !(tsw&ts) && !m7sel && !cgadsub && !cgwsel);
        if(tm&1)assert(m7a==m7d && m7a>=0 && m7a<=256 && !m7b && !m7c &&
                      m7x==128 && m7y==112 && !m7hofs && !m7vofs);
    }
    // Only the tail of a star with its anchor still inside the picture
    // can enter the right strip. Lower OAM indices take priority.
    uint8_t edge[8]={0};
    for(int i=127;i>=0;i--){
        const uint8_t *obj=oam+4*i;
        unsigned y=(line-1-obj[1])&255;
        if(y>=8 || obj[0]<249)continue;
        int size=(oam[512+(i>>2)]>>(2*(i&3)))&3;
        assert(!size && obj[2]<=4 && obj[3]==8);
        for(int x=256-obj[0];x<8;x++){
            int c=decode_px(0x6000+obj[2]*16,4,x,y);
            if(c)edge[obj[0]+x-256]=128+64+c;
        }
    }
    int v=112+(((line*m7d&~63)-112*m7d)>>8);
    for(int i=0;i<256;i++){
        int sx=i<128?i+256:i-256;
        int u=128+(((sx-128)*m7a)>>8);
        int color=0;
        if((tm&1) && (unsigned)u<256u && (unsigned)v<224u){
            int tile=vram[2*((v/8)*128+u/8)];
            color=vram[2*(64*tile+8*(v%8)+u%8)+1];
        }
        uint32_t gold=rgb(cgram[color]);
        s->hash=(s->hash^gold)*16777619u;
        int star=(!color && i<8)?edge[i]:0;
        uint32_t expected=star?rgb(cgram[star]):gold;
        if(expected!=wide_pixels[line-1][i] && fail++<6)
            fprintf(stderr,"Mismatch frame %u scene %d screen x%d line%d expected %08x read %08x.\n",
                    g_frame_count,route,sx,line,expected,wide_pixels[line-1][i]);
        if((gold&0xffffff) && color)added++;
        if((expected&0xffffff) && star){
            twinkles++;
            if(s->max_d<i+1)s->max_d=i+1;
        }
    }
    checked+=256;
    if(line==224){
        s->frames++;
        s->logo_frames+=(added!=0);s->star_frames+=(twinkles!=0);
        s->logo+=added;s->stars+=twinkles;
        seen|=1<<route;
    }
}
int __wrap_headless_run(const Options *o) {
    int16_t samples[4096];
    int saved=0,margin=getenv("MARGIN")?atoi(getenv("MARGIN")):128;
    setbuf(stdout,NULL);wide_capture=1;
    ui_change_margin(margin);
    const char *paths[]={getenv("FIRST"),getenv("STORY"),getenv("SHOWCASE")};
    if(paths[0] && paths[1] && paths[2])saved=1;
    for(int scene=0;scene<(saved?3:1);scene++){
        if(saved && !state_load(paths[scene]))return 2;
        names_start(NULL);ui_map_reset();ui_pointer_cancel();ui_change_margin(margin);
        for(int f=1;f<=(saved?461:28000);f++){
            ui_begin_tick(0,1);
            g_ppu_skip_render=(!saved && !(bgmode==7 && obsel==3));
            g_joy[0]=0;run_frame();ui_end_frame();
            while(apu_take_samples(samples,2048)>0){}
            if(!saved && seen==7 && ident()<0)break;
        }
    }
    for(int i=0;i<3;i++){
        Stats s=stats[i];
        printf("Opening %d, %u frames. Logo %u pixels on %u frames. Stars %u on %u frames, max extension %u. Art %08x.\n",i,s.frames,s.logo,s.logo_frames,s.stars,s.star_frames,s.max_d,s.hash);
        if(s.frames<400 || s.logo_frames!=41 || !s.stars || s.max_d>7 || s.logo!=stats[0].logo)fail++;
    }
    printf("%u side pixels checked, %d differences or failures.\n",checked,fail);
    return fail!=0;
}
