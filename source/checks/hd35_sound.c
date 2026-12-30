// Test the installed sound driver and the production mixer in memory.
// Include the APU implementation here for isolated DSP setup and snapshots.
// The archive linker will not pull in a second copy of this object.
#include <assert.h>
#include <stdlib.h>
#include "platform/platform.h"
#include "platform/savestate.h"
#include "ui/ui.h"
#include "../src/audio/apu.c"
void run_frame(void);

enum { FRAMES=12000 };
static uint8_t boot[72000],mid[72000];
static int16_t raw[2*FRAMES];
static void image(uint8_t *p,int save) {
    StateIO s={p,0,sizeof boot,save,0};
    apu_state(&s);
    assert(!s.err);
}

static void start_driver(void) {
    static const uint16_t addresses[]={0x500,0x1800,0x1a00,0x1900,0x1c00,0x1e00,0x5000,0xa000,0xdb00};
    image(boot,0);
    apu_reset();
    noise_lfsr=0x4000;
    g_apu_mute=0;
    for(unsigned i=0;i<sizeof addresses/sizeof *addresses;i++){
        char err[128];size_t off,len;
        unsigned a=addresses[i];
        assert(!audio_chain_block(g_rom,g_rom_size,a>=0xa000?2:0,a,&off,&len,err,sizeof err));
        assert(len<=sizeof aram-a);
        memcpy(aram+a,g_rom+off,len);
    }
    PC=0x500;
    for(int i=0;i<8 && !port_out[3];i++)apu_ticks(16384);
    assert(port_out[3]);
    apu_ticks(90000);
    image(boot,1);
}
static uint64_t total(int n) {
    uint64_t level=0;
    for(int i=0;i<2*n;i++)level+=abs(raw[i]);
    return level;
}
static uint64_t sound(int slot,int id,int m,int fx,int reload) {
    image(boot,0);
    apu_playback(1,m,fx);
    port_in[slot]=id;
    port_in[3]=port_out[3];
    if(reload) {
        apu_ticks(32*1800);
        image(mid,1);
        image(mid,0);
    }
    apu_ticks(32*FRAMES);
    assert(apu_take_samples(raw,FRAMES)==FRAMES);
    return total(FRAMES);
}
static void isolated(void) {
    start_driver();
    for(int slot=1;slot<=2;slot++) {
        int heard=0;
        for(int id=1;id<255;id++) {
            if(id==127 || id==128)continue; // empty slot and flagged zero
            uint64_t full=sound(slot,id,100,100,0);
            assert(sound(slot,id,100,0,0)==0);
            if(!full)continue;
            heard++;
            uint64_t half=sound(slot,id,100,50,0);
            assert(half*100>48*full && half*100<51*full);
            assert(sound(slot,id,0,100,0)==full);
        }
        assert(heard>140);
        assert(sound(slot,0x68,100,100,1)>0);
        assert(sound(slot,0x68,100,0,1)==0);
        printf("PASS driver port %d, %d audible requests muted at zero, half gain, independent music, reload during an effect.\n",slot,heard);
    }
}
enum { SAMPLES=250000 };
static int16_t mix[5][SAMPLES];
static int scene(const char *path,int rate,int m,int fx,int menu,int16_t *buf) {
    assert(state_load(path));
    apu_playback(rate,m,fx);
    int samples=0;
    for(int i=0;i<180;i++) {
        g_joy[0]=menu&&((i>=11 && i<15)||(i>=42 && i<46))?0x100:0;
        ui_begin_tick(i%rate,rate);
        g_ppu_skip_render=(i+1)%rate!=0;
        run_frame();
        ui_end_frame();
        int n=apu_take_samples(raw,2048);
        assert(n>=510/rate && n<=550/rate+4 && samples+2*n<SAMPLES);
        memcpy(buf+samples,raw,n*4);
        samples+=2*n;
    }
    return samples;
}
static void check_scene(const char *path,int menu,int rate) {
    int n=scene(path,rate,100,100,menu,mix[0]);
    assert(scene(path,rate,100,0,menu,mix[1])==n);
    assert(scene(path,rate,0,100,menu,mix[2])==n);
    assert(scene(path,rate,100,50,menu,mix[3])==n);
    assert(scene(path,rate,0,0,menu,mix[4])==n);
    uint64_t delta=0,half=0,music=0,effects=0;
    for(int i=0;i<n;i++) {
        // Compare to the music-only track, also when notes overlap.
        assert(!mix[4][i]);
        delta+=abs(mix[0][i]-mix[1][i]);
        half+=abs(mix[3][i]-mix[1][i]);
        music+=abs(mix[1][i]);
        effects+=abs(mix[2][i]);
    }
    fprintf(stderr,"%s %dx levels: %llu %llu %llu %llu\n",menu?"menu":"battle",rate,
            (unsigned long long)music,(unsigned long long)effects,(unsigned long long)delta,(unsigned long long)half);
    assert(music && effects && delta);
    assert(half*100>47*delta && half*100<53*delta);
    printf("PASS %s %dx, live SFX level above music, 0/50/100, both muted, %d stereo frames.\n",
        menu?"unit commands":"combat",rate,n/2);
}
int __wrap_headless_run(const Options *o) {
    (void)o;
    isolated();
    for(int r=1;r<=4;r++) {
        check_scene(getenv("MENU_STATE"),1,r);
        check_scene(getenv("FIGHT_STATE"),0,r);
    }
    return 0;
}
