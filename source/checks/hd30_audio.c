// In-memory checks only. Use installed audio and states. Do not export samples.
#include "snes.h"
#include "platform/savestate.h"
#include "platform/platform.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
void run_frame(void);
typedef struct {uint64_t level;unsigned count;uint32_t hash;} Reading;
static Reading measure(int rate,int music,int fx,int ticks) {
    assert(state_load(getenv("SCENE_STATE")));
    apu_playback(rate,music,fx);
    Reading r={0};
    for (int i=0;i<ticks*rate;i++) {
        run_frame();
        int16_t raw[4096];
        int n=apu_take_samples(raw,2048);
        assert(n>=512/rate && n<550/rate+4);
        r.count+=n;
        for(int k=0;k<2*n;k++) {
            r.level+=abs(raw[k]);
            if(r.count-n+(unsigned)(k/2)<16000)r.hash=(r.hash*33)^((uint16_t)raw[k]);
        }
    }
    return r;
}
int __wrap_headless_run(const Options *o) {
    int fight=!!getenv("FIGHT");
    Reading a=measure(1,100,100,180),b=measure(1,100,0,180),c=measure(1,0,100,180),
        d=measure(1,0,0,180),h=measure(1,50,0,180);
    printf("Signal totals at normal speed. Full %llu, music %llu, effects %llu, muted %llu, half music %llu\n",
        (unsigned long long)a.level,(unsigned long long)b.level,(unsigned long long)c.level,
        (unsigned long long)d.level,(unsigned long long)h.level);
    assert(d.level==0 && a.level && b.level);
    assert(h.level*100/b.level>=48 && h.level*100/b.level<=51);
    if(fight)assert(c.level);
    for(int i=1;i<=4;i++) {
        Reading m=measure(i,100,0,60);
        printf("%dx, output frames %u, first 16000 music frames %08x\n",i,m.count,m.hash);
        assert(m.count>=31940 && m.count<=31960);
        if(!fight)assert(m.hash==b.hash);
    }
    return 0;
}
