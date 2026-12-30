// Compare rolling lookahead to the HD40 full recomputation without saving
// audio. This executable alone has visibility into the private APU state.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "core/snes.h"
#include "platform/platform.h"
#include "platform/savestate.h"
#include "ui/ui.h"
#include "audio/apu.c"

// Uncached HD40 reference. It uses the current driver every time.
static int fresh_reserve(int16_t *out,int frames) {
    static OpeningSound live;
    if(!out || frames<=0 || frames>APU_LOOKAHEAD_MAX || sb_r!=sb_w || g_apu_mute ||
       !g_wram[0xd2] || (g_wram[0xd2]&0x80) || g_wram[0xd1]==0xfd) return 0;
    if(!opening_state(&live,1)) return 0;
    int r=sb_r,old_extra=extra,n=0;
    if(menu_valid) opening_state(&menu_sound,0);
    if(port_out[3] && !(port_out[3]&0x80)) {
        // Reference the long prediction with a different chunk size.
        // Never allow the live DSP ring to overflow during this test.
        for(int rest=frames;rest>0;) {
            int want=rest>997?997:rest;
            apu_ticks(32*want-dsp_acc);
            int got=apu_take_samples(out+2*n,want);
            n+=got; rest-=want;
            if(got!=want)break;
        }
    }
    opening_state(&live,0);
    extra=old_extra;
    sb_r=sb_w=r;
    return n;
}
void run_frame(void);
static int16_t drain[2*SAMPLE_BUF],expected[2*APU_LOOKAHEAD_MAX],actual[2*APU_LOOKAHEAD_MAX];
static unsigned calls,hits,extensions,misses,gated;
static unsigned long long equal_frames,reused;
static clock_t ref_cpu,test_cpu;
static const char *phase;
#define CHECK(x) do { if(!(x)) {fprintf(stderr,"%s call %u line %d: %s\n",phase,calls,__LINE__,#x);exit(1);} } while(0)

static int compare(int count) {
    calls++;
    static OpeningSound live,after,saved;
    static uint8_t memory[sizeof g_wram];
    CHECK(opening_state(&live,1));
    saved=menu_sound;
    memcpy(memory,g_wram,sizeof memory);
    uint64_t start=stream_index,cycles=g_cyc;
    int r=sb_r,w=sb_w,cost=extra,valid=menu_valid,title=menu_title,token=menu_token;
    int before=reserve_overlap();
    clock_t t=clock();
    int n=apu_reserve(actual,count);
    test_cpu+=clock()-t;
    CHECK(start==stream_index && cycles==g_cyc && r==sb_r && w==sb_w && cost==extra);
    CHECK(valid==menu_valid && title==menu_title && token==menu_token);
    CHECK(!memcmp(memory,g_wram,sizeof memory) && !memcmp(&saved,&menu_sound,sizeof saved));
    CHECK(opening_state(&after,1) && !memcmp(&live,&after,sizeof live));
    // The old routine rewinds the DSP. Restore only the new optimization
    // metadata around this probe so the next request sees the real cache.
    int size=reserve_count;
    uint64_t begin=reserve_begin;
    t=clock();
    int want=fresh_reserve(expected,count);
    ref_cpu+=clock()-t;
    reserve_count=size;
    reserve_begin=begin;
    stream_index=start;
    CHECK(opening_state(&after,1) && !memcmp(&live,&after,sizeof live));
    CHECK(n==want && (n==count || !n));
    if(!n) {gated++;return 0;}
    if(memcmp(expected,actual,n*4)) {
        int k=0;while(k<2*n && expected[k]==actual[k])k++;
        fprintf(stderr,"Mismatch at stereo frame %d of %d, overlap %d\n",k/2,n,before);
        CHECK(0);
    }
    equal_frames+=n;
    if(before>=n)hits++;
    else if(before)extensions++;
    else misses++;
    reused+=before<n?before:n;
    return n;
}
static void reload(const char *file) {
    apu_opening_end(0);
    CHECK(state_load(file) && !reserve_count);
    g_apu_mute=0;apu_playback(1,100,100);
    CHECK(compare(4608));
}
static void simulate(const char *file) {
    phase="gameplay";
    reload(file);
    for(int i=0;i<180;i++){
        int rate=1+(i/15)%4;
        apu_playback(rate,i/31%2?51:100,i/49%2?0:100);
        for(int j=0;j<rate;j++){
            ui_begin_tick(j,rate);g_joy[0]=0;g_ppu_skip_render=j+1<rate;
            run_frame();ui_end_frame();
        }
        apu_take_samples(drain,SAMPLE_BUF);
        compare((int[]){4608,8192,13824}[i/20%3]);
        if(i%9==0)compare(533);
    }
    phase="random advances";
    reload(file);
    uint32_t seed=0x4051a0e7;
    for(int i=0;i<96;i++){
        seed=seed*1664525u+1013904223u;
        apu_ticks(1+(int)(seed%38000));apu_take_samples(drain,SAMPLE_BUF);
        compare(1+(int)((seed>>4)%(SAMPLE_BUF-1)));
        if(i%15==1){compare(1);compare(8192);compare(SAMPLE_BUF-1);}
    }
    phase="separate opening/menu driver";
    reload(file);
    for(int i=0;i<5;i++){
        apu_opening_audio(drain,533,i==1?0:70,80,1);
        CHECK(menu_valid && !reserve_overlap());
        compare(4608);
    }
    apu_opening_end(1);
    CHECK(!reserve_count);
    compare(8192);
}
static void boundaries(const char *file) {
    phase="changed and unchanged ports";
    for(int i=0;i<4;i++) {
        reload(file);
        apu_sync();apu_take_samples(drain,SAMPLE_BUF);CHECK(compare(4608));
        apu_write_port(i,port_in[i]);CHECK(reserve_overlap()==4608);
        apu_write_port(i,port_in[i]^1);CHECK(!reserve_overlap());
        compare(8192);
    }
    phase="rate and gain";reload(file);
    // Pure deadline changes must retain exact samples, gain edits must not.
    apu_playback(4,100,100);CHECK(reserve_overlap()==4608 && compare(2048));
    CHECK(compare(SAMPLE_BUF) && compare(APU_LOOKAHEAD_MAX));
    for(int i=1;i<=4;i++){
        apu_playback(i,100,100);
        apu_ticks(32*532-dsp_acc);
        CHECK(apu_take_samples(drain,SAMPLE_BUF)==532);
        CHECK(reserve_overlap()==APU_LOOKAHEAD_MAX-532 && compare(APU_LOOKAHEAD_MAX));
    }
    apu_playback(4,20,100);CHECK(!reserve_overlap() && compare(2048));
    apu_playback(4,20,35);CHECK(!reserve_overlap() && compare(2048));
    phase="ineligible requests";
    CHECK(!compare(0) && !compare(APU_LOOKAHEAD_MAX+1));
    uint8_t d2=g_wram[0xd2],d1=g_wram[0xd1];
    g_wram[0xd2]=128;CHECK(!compare(1066));g_wram[0xd2]=d2;
    g_wram[0xd1]=253;CHECK(!compare(1066));g_wram[0xd1]=d1;
    g_apu_mute=1;CHECK(!compare(8192));apu_ticks(256);CHECK(!reserve_count);
    g_apu_mute=0;
    apu_ticks(64-dsp_acc);CHECK(!compare(1066) && apu_take_samples(drain,SAMPLE_BUF)==2);
    CHECK(compare(4608));
    phase="load and reset";
    CHECK(state_load(file) && !reserve_count);
    reload(file);apu_reset();CHECK(!reserve_count);
}
int __wrap_headless_run(const Options *o) {
    phase="input";CHECK(o->no_mods && o->no_sram && o->load_state);
    simulate(o->load_state);
    boundaries(o->load_state);
    CHECK(hits && extensions && misses && gated && reused);
    printf("PASS calls=%u exact_frames=%llu reused=%llu cached_hits=%u "
           "extensions=%u fresh=%u gated=%u cached_cpu_ms=%.2f fresh_cpu_ms=%.2f\n",
           calls,equal_frames,reused,hits,extensions,misses,gated,
           1000.0*test_cpu/CLOCKS_PER_SEC,1000.0*ref_cpu/CLOCKS_PER_SEC);
    return 0;
}
