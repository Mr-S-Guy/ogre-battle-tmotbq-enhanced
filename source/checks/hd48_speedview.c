// A transfer near the end of a hidden tick can draw part of the next
// frame. Compare the resulting picture with an all-ticks-rendered run.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "core/snes.h"
#include "core/wide.h"
#include "platform/platform.h"
#include "platform/savestate.h"
#include "game/names.h"
#include "ui/ui.h"
#include "res/crc32.h"
void run_frame(void);
typedef struct {
    uint32_t mid,side,ram,audio,tick;
    uint16_t row;
} Sample;
static Sample play(const char *file,int width,int batch,int skip) {
    assert(state_load(file));names_start(NULL);
    ui_map_reset();ui_pointer_cancel();ui_begin_targets("map cursor");ui_change_margin(width);
    memset(wide_pixels,0,sizeof wide_pixels);
    int16_t pcm[4096];int n;uint32_t audio=0;
    uint16_t row=0;
    for(int i=0;i<batch;i++) {
        g_ppu_skip_render=skip && i+1<batch;
        g_joy[0]=0;
        ui_begin_tick(i,batch);run_frame();ui_end_frame();
        if(i==batch-2)row=g_vcounter;
        while((n=apu_take_samples(pcm,2048))>0)audio=crc32_update(audio,pcm,n*4);
    }
    return (Sample){crc32_buf(wide_center(),256*224*4),crc32_buf(wide_pixels,sizeof wide_pixels),
       crc32_buf(g_wram,sizeof g_wram),audio,g_frame_count,row};
}
int __wrap_headless_run(const Options *o){
    int margin[]={0,21,71,128};
    int cases=0,diff=0,overrun=0;
    char file[1400];
    wide_capture=1;
    int index=0;
    while(scanf("%1399s",file)==1){
        for(int j=0;j<4;j++)for(int b=2;b<=4;b++){
            Sample a=play(file,margin[j],b,0),v=play(file,margin[j],b,1);
            if(a.row>=1 && a.row<=224)overrun++;
            if(a.mid!=v.mid || a.side!=v.side || a.tick!=v.tick || a.ram!=v.ram || a.audio!=v.audio){
                if(diff<10)fprintf(stderr,"Case %d width %d batch %d row %d differences center %d side %d RAM %d PCM %d tick %d\n",
                     index,margin[j],b,a.row,a.mid!=v.mid,a.side!=v.side,a.ram!=v.ram,a.audio!=v.audio,a.tick!=v.tick);
                diff++;
            }
            cases++;
        }
        index++;
    }
    printf("%s %d comparisons, %d overran into visible scanlines, %d mismatches. Compared original center, sides, RAM, sample stream and frame counter at 2x through 4x.\n",diff?"FAIL":"PASS",cases,overrun,diff);
    return diff>0;
}
