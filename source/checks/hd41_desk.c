// Compile the selected PPU directly to inspect its private scanline buffers.
// All reference work happens in the checker, outside the shipping program.
#include <assert.h>
#include "video/ppu.c"
#include "platform/platform.h"
#include "platform/savestate.h"

void run_frame(void);
void __real_ppu_render_line(int line);
static uint32_t full[224][256], saved[224][256];
static unsigned combat_frames;

static void compare_desk(void) {
    memcpy(saved,wide_pixels,sizeof saved);
    memcpy(desk,full,sizeof full);
    desk_finish();
    assert(!memcmp(saved,wide_pixels,sizeof saved));
}

void __wrap_ppu_render_line(int line) {
    if (line==1 && !g_ppu_skip_render) memset(desk,0x55,sizeof desk);
    __real_ppu_render_line(line);
    if (g_ppu_skip_render || line<1 || line>224 || desk_rows!=line) return;
    // The normal scanline has finished. Its BG1 pixels and masks are still
    // live. Reconstruct every input the original full-row path would use.
    assert(combat_layout());
    const PEnt *order=bgmode&8 ? pr_mode1h : pr_mode1;
    for (int x=0;x<256;x++) full[line-1][x]=compose_pixel(order,10,x,1);
    if (line==224) {
        compare_desk();
        combat_frames++;
    }
}

// Distinct row and column colors expose stale reads even on uniform scenes.
static void pattern(void) {
    bgmode=1; bgsc[0]=0x58; bgsc[2]=0x5c; bgnba[0]=0; bgnba[1]=5;
    inidisp=15; tm=1; ts=tmw=tsw=cgwsel=cgadsub=0;
    memset(lopq[0],1,sizeof lopq[0]);
    memset(lpri[0],0,sizeof lpri[0]);
    memset(desk,0x55,sizeof desk);
    desk_rows=0;
    for (int y=0;y<224;y++) {
        for (int x=0;x<256;x++) {
            lcol[0][x]=(uint16_t)((x*97+y*257)&32767);
            full[y][x]=compose_pixel(pr_mode1,10,x,1);
        }
        background_line(y+1,pr_mode1,10);
    }
    assert(desk_rows==224);
    unsigned written=0;
    for (int y=0;y<224;y++) for (int x=0;x<256;x++) {
        if (desk[y][x]==0x55555555u) continue;
        assert(desk[y][x]==full[y][x]);
        written++;
    }
    compare_desk();
#ifdef HD41_CHECK_SPARSE
    assert(written==9902);
#endif
    fprintf(stderr,"Desk test: %u source pixels composed, 57344 compared.\n",written);
}

static void record(const void *p,size_t n) {
    assert(fwrite(p,1,n,stdout)==n);
}

// Include both tile sizes, scrolling past map edges, mosaic widths 1..16,
// hires, offset-per-tile modes and the negative half of the Mode 7 strip.
static unsigned sample_word(void) {
    static uint32_t seed=41;
    seed=seed*1664525u+1013904223u;
    return seed>>16;
}
static void tiles(void) {
    for(size_t i=0;i<sizeof vram;i++) vram[i]=sample_word();
    for(int i=0;i<256;i++) cgram[i]=sample_word()&32767;
    g_hd_text=0;
    for(int mode=0;mode<8;mode++) for(int j=0;j<256;j++) {
        memset(lopq,0,sizeof lopq);memset(lcol,0,sizeof lcol);memset(lpri,0,sizeof lpri);
        int line=1+sample_word()%224;
        bgmode=mode|((j&16)?16:0);
        mosaic=((j&15)<<4)|1;
        cgwsel=sample_word();
        if(mode==7) {
            m7a=302;m7b=-27;m7c=37;m7d=213;
            m7x=128;m7y=112;m7hofs=sample_word()&511;m7vofs=sample_word()&511;
            m7sel=sample_word();setini=sample_word();
            render_mode7(line,j>>7);
        } else {
            static const int bpp[]={2,4,4,8,8,4,4};
            for(int k=0;k<3;k++) {
                bgsc[k]=sample_word();bghofs[k]=sample_word()&1023;
                bgvofs[k]=sample_word()&1023;
            }
            bgnba[0]=sample_word();
            render_bg(0,bpp[mode],line,j&32?256:0);
        }
        record(lopq,2*sizeof lopq[0]);
        record(lcol,2*sizeof lcol[0]);
        record(lpri,2*sizeof lpri[0]);
    }
}
int __wrap_headless_run(const Options *o) {
    const char *path=getenv("HD41_STATE");
    assert(path && state_load(path));
    wide_capture=1;
    const int margins[]={1,71,88,128};
    for (int i=0;i<o->frames;i++) {
        int rate=1+((i/8)%4);
        if (!(i%8)) ui_change_margin(margins[(i/8)%4]);
        apu_playback(rate,100,100);
        for (int j=0;j<rate;j++) {
            ui_begin_tick(j,rate);
            g_ppu_skip_render=j+1<rate;
            run_frame();
            ui_end_frame();
        }
        const HdCell *cells;
        int n=ppu_hd_cells(&cells);
        int16_t pcm[4096];
        int samples=apu_take_samples(pcm,2048);
        assert(samples>=0 && samples<=2048);
        record(g_framebuf,224*256*sizeof *g_framebuf);
        record(wide_pixels,sizeof wide_pixels);
        record(&n,sizeof n);
        record(cells,(size_t)n*sizeof *cells);
        record(g_wram,sizeof g_wram);
        record(&samples,sizeof samples);
        record(pcm,(size_t)samples*4);
    }
    assert(combat_frames>0);
    fprintf(stderr,"Compared %u complete combat frames, %u side pixels. HD font %d.\n",
            combat_frames,combat_frames*224*256,o->hd_font);
    pattern();
    tiles();
    return 0;
}
