// Five-way restore during a frozen display, different previous scenes.
// Only disposable profiles. No simulation tick is allowed during a restore.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "core/snes.h"
#include "core/wide.h"
#include "core/hdtext.h"
#include "platform/platform.h"
#include "platform/paths.h"
#include "platform/savestate.h"
#include "game/names.h"
#include "ui/ui.h"
#include "res/crc32.h"
void run_frame(void);
typedef struct {
    uint32_t mem,mid,side,n;
    int idx,width;
} Snapshot;
static Snapshot recent[5];
static int checks,wrong,swaps;
static char paths[190][1800];
static unsigned char prev[1024*1024],post[1024*1024];
static size_t snapshot(unsigned char *dst) {
    StateIO s={dst,0,sizeof prev,1,0};
    snes_state(&s);ppu_state(&s);dma_state(&s);apu_state(&s);
    assert(!s.err);return s.pos;
}
static uint32_t center(void){return crc32_buf(wide_center(),256*224*4);}
static uint32_t sides(void){return crc32_buf(wide_pixels,sizeof wide_pixels);}
static void restore(int j,int width,int cycle){
    Snapshot q=recent[j];
    assert(history_load(j));
    ui_map_reset();ui_pointer_cancel();ui_change_margin(width);
    size_t n=snapshot(prev);
    assert(q.mem==crc32_buf(g_wram,sizeof g_wram) && q.n==g_frame_count);
    int hit=history_restore_view();
    if (q.width!=width) {
        ui_change_margin(q.width);wide_repaint_map();swaps++;
    }
    assert(n==snapshot(post) && !memcmp(prev,post,n));
    if (!hit || q.mid!=center() || q.side!=sides()) {
        if(wrong<12)fprintf(stderr,"Cycle %d idx %d slot %d cache %d width %d->%d center %d side %d\n",
              cycle,q.idx,j,hit,width,q.width,q.mid==center(),q.side==sides());
        wrong++;
    }
    checks++;
}
int __wrap_headless_run(const Options *o) {
    assert(o->no_mods && o->no_sram);
    wide_capture=1;
    int count=0;
    while(count<190 && scanf("%1799s",paths[count])==1)count++;
    assert(count>=100);
    int widths[]={0,1,12,21,32,52,71,72,96,127,128};
    int cycles=getenv("SAMPLES")?atoi(getenv("SAMPLES")):1024;
    for(int i=0;i<cycles;i++){
        int idx=(i*37+i/count)%count;
        assert(state_load(paths[idx]));names_start(NULL);
        ui_map_reset();ui_pointer_cancel();ui_begin_targets("map cursor");
        int width=widths[(i*5)%11];
        ui_change_margin(width);
        int warm=2+(i%9);
        for (int z=0;z<warm;z++) {
            g_joy[0]=0;
            g_ppu_skip_render=z+1<warm;
            ui_begin_tick(0,1);run_frame();ui_end_frame();
            int16_t pcm[4096];while(apu_take_samples(pcm,2048)){}
        }
        memmove(recent+1,recent,sizeof recent-sizeof recent[0]);
        recent[0]=(Snapshot){crc32_buf(g_wram,sizeof g_wram),center(),sides(),g_frame_count,idx,width};
        assert(history_save());
        if(i>=4)for(int v=0;v<5;v++)restore((v*3+i)%5,widths[(i+v*3)%11],i);
        if(!(i%128))fprintf(stderr,"Rotation %d, checked %d, issues %d\n",i,checks,wrong);
    }
    // Optional cache can disappear or suffer a partial write. A stale cache
    // must never damage the actual save or revive the previous side pixels.
    char file[1400];paths_user_file(file,sizeof file,"hd-view.cache");
    FILE *f=fopen(file,"wb");assert(f);fwrite("HD48VIEW",1,8,f);assert(!fclose(f));
    int failures=0;
    for(int i=0;i<10;i++){
        if(i==5)assert(!remove(file));
        memset(wide_pixels,0xaa,sizeof wide_pixels);
        assert(history_load(i%5));ui_map_reset();
        assert(!history_restore_view());
        assert(recent[i%5].mem==crc32_buf(g_wram,sizeof g_wram));
        for(int y=0;y<224;y++)for(int x=0;x<256;x++)assert(!wide_pixels[y][x]);
        const HdCell *hd;assert(!ppu_hd_cells(&hd));failures++;
    }
    printf("%s %d checkpoint files, %d rotations, %d paused loads over five slots, %d cross-width, %d mismatch, %d missing/torn cache loads. Machine snapshots unchanged.\n",wrong?"FAIL":"PASS",count,cycles,checks,swaps,wrong,failures);
    return !!wrong;
}
