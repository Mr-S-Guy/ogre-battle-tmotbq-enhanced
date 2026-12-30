// Check freshly saved APU states on both effect request ports. The probe
// uses the local game's own driver and does not write any samples to disk.
#define __wrap_headless_run archived_test
#include "hd35_sound.c"
#undef __wrap_headless_run
#include "platform/paths.h"
static uint8_t retained[STATE_SLOTS][72000];
static uint8_t old_mid[72000],roundtrip[72000];
static int16_t ref[2*533];
static const unsigned gain[][2]={{100,0},{0,100},{100,100},{0,0},{100,50},{35,78}};
// The existing byte layout. Old readers use the driver's current voice
// map as their initial guess, then naturally replace the cached output.
static void old_image(uint8_t *p,int save) {
    StateIO io={p,0,sizeof old_mid,save,0},*s=&io;
    SIO(s, aram); SIO(s, A); SIO(s, X); SIO(s, Y); SIO(s, SP); SIO(s, PC);
    SIO(s, fN); SIO(s, fV); SIO(s, fP); SIO(s, fB); SIO(s, fH); SIO(s, fI); SIO(s, fZ); SIO(s, fC);
    SIO(s, port_in); SIO(s, port_out); SIO(s, control); SIO(s, dspaddr); SIO(s, tgt); SIO(s, tstage); SIO(s, tcnt);
    SIO(s, tacc01); SIO(s, tacc2); SIO(s, halted); SIO(s, spc_cyc); SIO(s, dsp_acc);
    SIO(s, dsp); SIO(s, vc); SIO(s, env_counter); SIO(s, noise_lfsr); SIO(s, echo_hist); SIO(s, echo_hpos);
    SIO(s, echo_pos); SIO(s, endx); SIO(s, kon_pending);
    if(!save){sb_w=sb_r=0;last_effect=effect_voices();}
    assert(!io.err);
}
static uint32_t render(int16_t *out) {
    apu_ticks(32*533-dsp_acc);
    assert(apu_take_samples(out,533)==533 && sb_w==sb_r);
    return apu_hash();
}
int __wrap_headless_run(const Options *o) {
    assert(o->no_mods && o->no_sram);
    const char *temp=getenv("HD39_SOUND_TEMP");
    int slots=0;
    if(temp) {
        char time[32];
        assert(!strcmp(temp,paths_user()));
        for(int k=0;k<STATE_SLOTS;k++)assert(history_read(k,time,sizeof time)==0);
    }
    start_driver();
    int windows=0,eligible=0,wrong=0,leak=0,differences=0,peak=0,old_count=0;
    for(int slot=1;slot<=2;slot++) for(int id=1;id<255;id++) {
        if(id==127 || id==128)continue;
        image(boot,0);
        port_in[slot]=id;port_in[3]=port_out[3];
        for(int f=0;f<120;f++) {
            windows++;
            apu_playback(1,100,0);
            uint8_t tag=last_effect,assigned=effect_voices();
            int active=0;
            for(int k=0;k<8;k++)if(((tag^assigned)&(1<<k)) && vc[k].active && vc[k].env)active++;
            if(active) {
                eligible++;
                image(mid,1);old_image(old_mid,1);
                if(temp) {
                    // Save a real manual state during the release. Its
                    // tagged APU section must survive history rotation.
                    memcpy(retained[slots++%STATE_SLOTS],mid,sizeof mid);
                    assert(history_save());
                    last_effect=0;
                    assert(history_load(0));
                } else image(mid,0);
                image(roundtrip,1);
                assert(!memcmp(roundtrip,mid,sizeof mid));
                for(int b=0;b<(int)(sizeof gain/sizeof gain[0]);b++) {
                    // Reference from the live, uninterrupted mix, followed
                    // by the same samples after a save-state round trip.
                    image(mid,0);last_effect=tag;
                    apu_playback(1,gain[b][0],gain[b][1]);
                    uint32_t check=render(ref);
                    image(mid,0);
                    assert(render(raw)==check);
                    if(memcmp(ref,raw,sizeof ref)) {
                        wrong++;
                        if(b==0){
                            leak++;
                            for(int i=0;i<2*533;i++)if(ref[i]!=raw[i]){
                                int d=abs(ref[i]-raw[i]);
                                differences++;if(d>peak)peak=d;
                            }
                        }
                    }
                    if(b==2)assert(!memcmp(ref,raw,sizeof ref));
                    // In either direction an older build can only use
                    // its original map. The new cache bit must not change
                    // how that code would have played this exact state.
                    old_image(old_mid,0);assert(render(ref)==check);
                    old_image(mid,0);assert(render(raw)==check && !memcmp(ref,raw,sizeof ref));
                    image(old_mid,0);assert(render(raw)==check && !memcmp(ref,raw,sizeof ref));
                    old_count+=2;
                }
                image(mid,0);last_effect=tag;apu_playback(1,100,0);
            }
            apu_ticks(32*533-dsp_acc);
            assert(apu_take_samples(raw,FRAMES)==533);
        }
    }
    if(temp) {
        assert(slots==eligible && slots>=STATE_SLOTS);
        for(int k=0;k<STATE_SLOTS;k++) {
            assert(history_load(k));
            image(roundtrip,1);
            assert(!memcmp(roundtrip,retained[(slots-1-k)%STATE_SLOTS],sizeof roundtrip));
        }
        printf("PASS %d manual states retained the complete APU image on reload and all %d history positions matched.\n",slots,STATE_SLOTS);
    }
    printf("CHECK %d effect windows, %d active voice reassignment cases, %d gain comparisons, %d differences, %d muted output differences, %d mismatched channel samples, peak %d, %d cross-version comparisons.\n",windows,eligible,eligible*6,wrong,leak,differences,peak,old_count);
    fflush(stdout);
    assert(windows==60480 && eligible && old_count==eligible*12);
    if(!getenv("HD39_OBSERVE")){
        assert(!wrong && !leak && !differences);
        puts("PASS uninterrupted and restored releases matched exactly for all six gain pairs, including both muted and both at full volume.");
    }
    return 0;
}
