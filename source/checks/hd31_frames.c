// Compare each visible picture and PCM block using compact checksums.
// Run the reference and accelerated paths in separate clean processes.
#include "snes.h"
#include "wide.h"
#include "hdtext.h"
#include "platform/savestate.h"
#include "platform/platform.h"
#include "ui/ui.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

void run_frame(void);
static uint64_t digest(const void *data,size_t n) {
    const uint8_t *p=data;
    uint64_t h=5381;
    for(size_t i=0;i<n;i++) h=(h*33)^p[i];
    return h;
}

int __wrap_headless_run(const Options *o) {
    int ref=!!getenv("HD31_REFERENCE");
    int rate=atoi(getenv("RATE"));
    assert(rate>=1 && rate<=4 && o->hd_font);
    assert(state_load(getenv("SCENE_STATE")));
    wide_capture=1;
    ui_change_margin(71);
    apu_playback(rate,100,100);
    for(int i=0;i<o->frames;i++) {
        for(int j=0;j<rate;j++) {
            ui_begin_tick(j,rate);
            g_ppu_skip_render=!ref && (j+1<rate);
            run_frame();
            ui_end_frame();
        }
        assert(!g_ppu_skip_render);
        const HdCell *cells;
        int count=ppu_hd_cells(&cells);
        int16_t pcm[4096];
        int n=apu_take_samples(pcm,2048);
        assert(n>=520 && n<=540);
        printf("%d %d %d %d %d %016llx %016llx %016llx %016llx %016llx %016llx\n",
            i,n,count,wide_rows,wide_stage_hud,
            (unsigned long long)digest(pcm,n*4),
            (unsigned long long)digest(g_framebuf,224*256*4),
            (unsigned long long)digest(wide_pixels,sizeof wide_pixels),
            (unsigned long long)digest(cells,count*sizeof *cells),
            (unsigned long long)digest(g_wram,sizeof g_wram),
            (unsigned long long)digest(g_sram,sizeof g_sram));
    }
    return 0;
}
