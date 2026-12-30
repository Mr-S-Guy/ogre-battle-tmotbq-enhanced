// Direct, deterministic device pulls with the SDL device paused.
#define SDL_MAIN_HANDLED
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "core/cpu.h"
#include "platform/platform.h"
#include "platform/savestate.h"
#include "platform/audio_output.h"
#include "ui/ui.h"
extern int g_apu_mute;
void run_frame(void);
static int16_t a[2*OUTPUT_SPARE],b[2*OUTPUT_SPARE],heard[2*OUTPUT_SPARE];
static unsigned char before[72000],after[72000];
static void snapshot(unsigned char *p) {
    StateIO io={p,0,sizeof before,1,0};
    apu_state(&io);assert(!io.err);
}
static void clock_test(const char *state) {
    for(int rate=1;rate<=4;rate++) {
        assert(state_load(state));
        g_apu_mute=0;
        apu_playback(rate,100,100);
        for(int t=0;t<rate*6;t++){
            run_frame();ui_end_frame();
            while(apu_take_samples(a,OUTPUT_SPARE)) {}
        }
        snapshot(before);
        assert(apu_reserve(a,OUTPUT_SPARE)==OUTPUT_SPARE);
        assert(!apu_take_samples(b,OUTPUT_SPARE));
        snapshot(after);
        assert(!memcmp(before,after,sizeof before));
        assert(apu_reserve(b,OUTPUT_SPARE)==OUTPUT_SPARE && !memcmp(a,b,sizeof a));
        int sample=0;
        for(int i=0;i<5;i++) {
            for(int j=0;j<rate;j++){run_frame();ui_end_frame();}
            int n=apu_take_samples(b,OUTPUT_SPARE);
            assert(n>=520 && n<=540);
            assert(!memcmp(a+2*sample,b,n*4));
            sample+=n;
        }
        printf("PASS %dx audio state unchanged and next %d stereo frames matched.\n",rate,sample);
    }
}
static void callback_test(void) {
    assert(!SDL_InitSubSystem(SDL_INIT_AUDIO));
    SDL_AudioSpec w={.freq=32000,.format=AUDIO_S16SYS,.channels=2,.samples=512},got;
    output_init(&w,1);
    SDL_AudioDeviceID d=SDL_OpenAudioDevice(NULL,0,&w,&got,0);assert(d);
    for(int k=0;k<2*OUTPUT_SPARE;k++)a[k]=k-6100;
    for(int t=0;t<42;t++){
        assert(!output_queue(d,a,532*4));
        assert(output_depth(d)==532*4);
        output_reserve(d,a+1064,4096);
        assert(output_depth(d)==532*4);
        w.callback(NULL,(Uint8*)heard,2048*4);
        assert(!memcmp(a,heard,2048*4) && !output_depth(d));
        assert(output_balance(d)==532-2048);
        for(int i=532;i<2660;i+=532)assert(!output_queue(d,a+2*i,532*4));
        assert(output_depth(d)==612*4);
        w.callback(NULL,(Uint8*)heard,612*4);
        assert(!memcmp(a+4096,heard,612*4));
        assert(!output_balance(d));
    }
    OutputStats s=output_stats(d);
    assert(s.continued==42*1516 && s.reconciled==s.continued && !s.underruns && !s.joins);
    output_clear(d);
    output_reserve(d,a,4096);
    w.callback(NULL,(Uint8*)heard,256*4);
    memcpy(b,a,sizeof b);
    for(int i=64;i<2*532;i++)b[i]=1900;
    assert(!output_queue(d,b,532*4));
    assert(output_depth(d)==500*4 && output_stats(d).joins==1);
    w.callback(NULL,(Uint8*)heard,500*4);
    for(int i=64;i<2*500;i++)assert(heard[i]==1900);
    // The menu can open after more than the whole physical queue has
    // played from a prediction. Only the new suffix can consume capacity.
    output_reserve(d,a,OUTPUT_SPARE);
    w.callback(NULL,(Uint8*)heard,26500*4);
    assert(!memcmp(a,heard,26500*4));
    assert(output_heard_prefix(d,a,0,26500));
    assert(!output_heard_prefix(d,a,0,26501));
    assert(!output_queue(d,a,(26500+1600)*4));
    assert(output_depth(d)==4*1600);
    w.callback(NULL,(Uint8*)heard,1600*4);
    assert(!memcmp(a+2*26500,heard,4*1600));
    output_clear(d);
    output_reserve(d,a,OUTPUT_SPARE);
    w.callback(NULL,(Uint8*)heard,26500*4);
    memcpy(b,a,sizeof b);
    b[2*24001]^=1;
    assert(output_heard_prefix(d,b,0,24000));
    assert(!output_heard_prefix(d,b+2*24000,24000,532));
    assert(!output_queue(d,b,24532*4));
    assert(output_depth(d)==4*531);
    output_clear(d);
    assert(output_queue(d,a,16385*4)<0 && !output_depth(d));
    assert(!output_stats(d).underruns);
    puts("PASS deep pause catch-up, changed sound, bounded committed queue, overflow rejected.");
    output_reserve(d,a,4096);output_clear(d);
    w.callback(NULL,(Uint8*)heard,512*4);
    for(int i=0;i<1024;i++)assert(!heard[i]);
    assert(output_stats(d).underruns==1 && output_stats(d).missing==512);
    SDL_CloseAudioDevice(d);
    puts("PASS 42 queue cycles across ring boundaries, no added committed delay, new effect preserved, load flush and deliberate starvation counted.");
}
int __wrap_headless_run(const Options *o) {
    clock_test(o->load_state);callback_test();return 0;
}
