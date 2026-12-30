// Compare the complete projected map and game RAM to HD45, then move a
// controlled camera across all four boundaries using each map's real tiles.
#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snes.h"
#include "core/cpu.h"
#include "platform/savestate.h"
#include "game/names.h"
#include "game/name_session.h"
#include "platform/platform.h"
#include "video/ppu.c"
extern void run_frame(void);

static FILE *ref;
static unsigned protected,changed,snapshots,sweeps,overlap,extra;
static uint32_t previous[224][512];
static int sky(int id){return id==16 || (id>=25 && id<=27);}
static void compare_block(const void *src,size_t n) {
    static unsigned char old[sizeof g_wram];
    assert(n<=sizeof old);
    if(BASELINE)assert(fwrite(src,1,n,ref)==n);
    else assert(fread(old,1,n,ref)==n && !memcmp(src,old,n));
}
static void compare_frame(int id,int margin) {
    compare_block(g_wram,sizeof g_wram);
    compare_block(vram,sizeof vram);
    compare_block(cgram,sizeof cgram);
    compare_block(m7l_on+1,224);
    compare_block(m7l_flip+1,224);
    compare_block(m7l_bx+1,224*sizeof m7l_bx[0]);
    compare_block(m7l_by+1,224*sizeof m7l_by[0]);
    compare_block(m7l_a+1,224*sizeof m7l_a[0]);
    compare_block(m7l_c+1,224*sizeof m7l_c[0]);
    if(!BASELINE)assert(fread(previous,1,sizeof previous,ref)==sizeof previous);
    int w=8*ram16(0x14d3), h=8*ram16(0x14d5);
    assert(w && h && wide_rows==224);
    for(int y=0;y<224;y++)for(int x=-128;x<384;x++) {
        uint32_t c=(unsigned)x<256?g_framebuf[256*y+x]:wide_pixels[y][x&255];
        int u,v;
        assert(ppu_m7_to_map(x,y,&u,&v));
        if(BASELINE) previous[y][x+128]=c;
        else if(!margin || sky(id) || ((unsigned)u<(unsigned)w && (unsigned)v<(unsigned)h)) {
            assert(c==previous[y][x+128]);
            ++protected;
        }else changed+=c!=previous[y][x+128];
    }
    if(BASELINE)assert(fwrite(previous,1,sizeof previous,ref)==sizeof previous);
    snapshots++;
}

#if !BASELINE
static void sweep(int id) {
    int w=8*ram16(0x14d3), h=8*ram16(0x14d5);
    ui_change_margin(128);
    terrain_begin();
    if(sky(id)){assert(!rim.w && !rim.h);return;}
    assert(w==rim.w && h==rim.h);
    // A horizontal sweep and a transposed sweep simulate moving the
    // camera one world pixel at a time along both map axes.
    m7x=m7y=512;mosaic=0;
    for(int axis=0;axis<2;axis++)for(int edge=0;edge<4;edge++)for(int seg=0;seg<3;seg++){
        m7a=m7d=axis?0:256;m7b=m7c=axis?256:0;
        int cx=edge<2 ? (edge?w:0) : seg*w/2;
        int cy=edge<2 ? seg*h/2 : (edge==3?h:0);
        uint16_t prior[512],row[512];uint8_t old_op[512],op[512];
        for(int p=-32;p<=32;p++){
            m7hofs=(axis?cy:cx)-128+p; m7vofs=(axis?cx:cy)-112;
            for(int outer=0;outer<2;outer++){
                render_mode7(112,outer);
                for(int i=0;i<256;i++){
                    int x=outer?(i<128?i+256:i-256):i;
                    int mx=axis?cx:m7hofs+x, my=axis?m7hofs+x:cy;
                    if((unsigned)mx>=(unsigned)w || (unsigned)my>=(unsigned)h) {
                        assert(lopq[0][i] && lcol[0][i]!=0);
                        extra++;
                    }
                    row[128+x]=lcol[0][i];op[128+x]=lopq[0][i];
                }
            }
            if(p>-32)for(int i=0;i<511;i++){
                assert(op[i]==old_op[i+1] && (!op[i] || row[i]==prior[i+1]));
                overlap++;
            }
            memcpy(prior,row,sizeof prior);memcpy(old_op,op,sizeof old_op);
            sweeps++;
        }
    }
    // The sea animates by rotating palette entries 32..47. A point in
    // distant haze must remain still through every phase.
    int haze=terrain_beyond(-120,5);
    for(int k=0;k<16;k++){
        uint16_t tmp=cgram[32];memmove(cgram+32,cgram+33,15*sizeof *cgram);cgram[47]=tmp;
        assert(terrain_beyond(-120,5)==haze);
    }
    // A title layout, unknown tile set and zero margin all fall back.
    uint8_t a=bgsc[0], b=bgsc[1];
    bgsc[0]=2;bgsc[1]=10;terrain_begin();assert(!rim.w);
    bgsc[0]=a;bgsc[1]=b;
    uint8_t material=vram[129];vram[129]=0;terrain_begin();assert(!rim.w);vram[129]=material;
    ui_change_margin(0);terrain_begin();assert(!rim.w);
}
#endif

int __wrap_headless_run(const Options *o) {
    assert(o->no_sram && o->no_mods && getenv("STAGES"));
    ref=fopen("test.frames",BASELINE?"wb":"rb");assert(ref);
    wide_capture=1;
    for(int id=0;id<30;id++){
        char path[1536];snprintf(path,sizeof path,"%s/%s_%02d.state",getenv("STAGES"),id==29?"story":"field",id==29?24:id);
        int widths[]={0,71,128};
        for(int j=0;j<3;j++){
            assert(state_load(path));names_start(NULL);ui_map_reset();ui_pointer_cancel();ui_change_margin(widths[j]);
            for(int i=0;i<3;i++){
                int16_t audio[4096];g_ppu_skip_render=0;g_joy[0]=0;
                ui_begin_tick(0,1);run_frame();ui_end_frame();names_frame();
                while(apu_take_samples(audio,2048)){}
                assert(!cpu.stp);
            }
            compare_frame(id,widths[j]);
        }
#if !BASELINE
        sweep(id);
#endif
    }
    if(!BASELINE){
        assert(fgetc(ref)==EOF && snapshots==90 && changed && extra && overlap);
        printf("PASS %u projected frames on 29 stages plus the ending map. RAM, VRAM, palette, projection and %u protected pixels matched HD45. %u off-board pixels changed.\n",snapshots,protected,changed);
        printf("PASS %u horizontal and vertical camera samples, %u overlapping pixel pairs, %u off-board terrain samples, 16 wave phases per land map. Four sky maps preserved.\n",sweeps,overlap,extra);
    }
    assert(!fclose(ref));return 0;
}
