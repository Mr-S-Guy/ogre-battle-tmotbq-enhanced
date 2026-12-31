// Exercise the real frontend at a controlled virtual clock. SDL display
// and events are live, the speaker consumes 512 stereo frames every 16 ms.
// Only aggregate statistics leave this process. No audio files are created.
#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <SDL.h>
#include "platform/audio_output.h"
#include "platform/pacing.h"
#include "snes.h"
#include "ui/ui.h"
static SDL_AudioSpec speaker;
static SDL_Window *window;
static SDL_Joystick *pad;
static Uint64 clock_us=1000000, next_pull;
static unsigned started,depth,starved,shortfall,pulls,writes,frames,pictures,held,speeds[5],rates,swaps,last,stalls,scroll,checks,rate,batch;
static int opened;
enum { DEV=7 };
SDL_AudioDeviceID __wrap_SDL_OpenAudioDevice(const char *name,int capture,const SDL_AudioSpec *spec,SDL_AudioSpec *result,int allowed) {
    assert(spec->freq==32000 && spec->samples==512 && spec->format==AUDIO_S16SYS && spec->channels==2);
    assert(!capture && !allowed);
    *result=speaker=*spec;
    opened=1;
    return DEV;
}
void __wrap_SDL_LockAudioDevice(SDL_AudioDeviceID d) { assert(d==DEV); }
void __wrap_SDL_UnlockAudioDevice(SDL_AudioDeviceID d) { assert(d==DEV); }
void __wrap_SDL_PauseAudioDevice(SDL_AudioDeviceID d,int pause) {
    assert(d==DEV);
    if(!pause && !started)next_pull=clock_us+16000;
    started=!pause;
}
void __wrap_SDL_ClearQueuedAudio(SDL_AudioDeviceID d) {assert(d==DEV);depth=0;}
Uint32 __wrap_SDL_GetQueuedAudioSize(SDL_AudioDeviceID d) {assert(d==DEV);return 4*depth;}
int __wrap_SDL_QueueAudio(SDL_AudioDeviceID d,const void *p,Uint32 n) {
    assert(d==DEV && p && !(n%4));
    depth+=n/4;return 0;
}
static void advance(Uint64 us) {
    clock_us+=us;
    if(!opened || !started)return;
    while(next_pull<=clock_us) {
        if(speaker.callback) {
            int16_t p[1024];
            speaker.callback(speaker.userdata,(Uint8*)p,sizeof p);
        } else if(depth<512) {starved++;shortfall+=512-depth;depth=0;}
        else depth-=512;
        next_pull+=16000;
        pulls++;
    }
}
Uint64 __wrap_SDL_GetPerformanceCounter(void) {return clock_us;}
Uint64 __wrap_SDL_GetPerformanceFrequency(void) {return 1000000;}
void __wrap_SDL_Delay(Uint32 ms){advance(1000u*ms);}
SDL_Window *__wrap_SDL_GetMouseFocus(void){return window;}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void){return window;}
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window *,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int i,Uint32 flags) {
    window=w;SDL_SetWindowSize(w,640,448);
    SDL_VirtualJoystickDesc v={.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION,.type=SDL_JOYSTICK_TYPE_GAMECONTROLLER,.naxes=SDL_CONTROLLER_AXIS_MAX,.nbuttons=SDL_CONTROLLER_BUTTON_MAX,.vendor_id=0x045e,.product_id=0x02ea,.name="Xbox One Controller"};
    int index=SDL_JoystickAttachVirtualEx(&v);
    assert(index>=0 && (pad=SDL_JoystickOpen(index)));
    return __real_SDL_CreateRenderer(w,i,SDL_RENDERER_SOFTWARE);
}
int __real_pace_batch(const Pacing *,int);
int __wrap_pace_batch(const Pacing *pace,int requested) {
    rate=__real_pace_batch(pace,requested);assert(rate==requested && rate>=1 && rate<=4);
    speeds[rate]++;rates++;swaps+=last && last!=rate;last=rate;
    batch=0;return rate;
}
void __real_run_frame(void);
static unsigned long long batch_start;
void __wrap_run_frame(void) {
    if(!batch)batch_start=g_cyc;
    ++batch;frames++;assert(g_ppu_skip_render==(batch<rate));
    __real_run_frame();
}
static void key(SDL_Keycode k,int down) {
    SDL_Event ev={.type=down?SDL_KEYDOWN:SDL_KEYUP};ev.key.keysym.sym=k;
    assert(SDL_PushEvent(&ev)>0);
}
static void press(SDL_Keycode k){key(k,1);key(k,0);}
static void spin(int y) {
    SDL_Event ev={.type=SDL_MOUSEWHEEL};ev.wheel.y=y;
#if SDL_VERSION_ATLEAST(2,0,18)
    ev.wheel.preciseY=(float)y;
#endif
    assert(SDL_PushEvent(&ev)>0);scroll++;
}
static void rt(int down) {
    assert(SDL_JoystickSetVirtualAxis(pad,SDL_CONTROLLER_AXIS_TRIGGERRIGHT,down?22000:-32768)==0);
}
static uint8_t mem[sizeof g_wram];
static unsigned at;
int __real_output_queue(SDL_AudioDeviceID,const void *,Uint32);
int __wrap_output_queue(SDL_AudioDeviceID d,const void *data,Uint32 n) {
    assert(d==DEV && !(n%4));
    int q=++writes;
    if(q>130 && q<=235){
        assert(!memcmp(mem,g_wram,sizeof mem) && frames==at);checks++;
        assert(n>=532*4 && n<=20*540*4);
    } else {
        // A checkpoint may resume partway through its first video frame.
        // Check actual elapsed master clocks as in hd39_sound_transitions.
        // Keep the normal frame-size bounds on every subsequent block.
        assert(batch==rate && rate && g_cyc>batch_start);
        unsigned long long elapsed=g_cyc-batch_start;
        int expected=(int)((elapsed*32000+10738636*rate)/(21477272*rate));
        assert(abs((int)(n/4)-expected)<=3 && n>0 && n<=541*4);
        if(q!=1)assert(n>=520*4);
    }
    int rc=__real_output_queue(d,data,n);
    assert(!rc);
    if(q<70 || q>=235) press(SDLK_1+((q*3)&3));
    if(q>=70 && q<130)rt(!(q&1));
    if(q==130){memcpy(mem,g_wram,sizeof mem);at=frames;press(SDLK_ESCAPE);}
    if(q==131){press(SDLK_RIGHT);press(SDLK_RETURN);} // Reputation
    if(q==183){press(SDLK_ESCAPE);press(SDLK_DOWN);press(SDLK_RETURN);}
    if(q>=132 && q<233) for(int i=0;i<4;i++)spin((q/7)&1?1:-1);
    if(q==234 || q==235)press(SDLK_ESCAPE);
    if(q==268)key(SDLK_SPACE,1);
    if(q==320){SDL_Event ev={.type=SDL_QUIT};assert(SDL_PushEvent(&ev)>0);}
    return rc;
}
void __real_SDL_RenderPresent(SDL_Renderer *);
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    __real_SDL_RenderPresent(r);
    pictures++;
    int idle=writes==268 && pictures>writes;
    if(idle){
        assert(!started && !output_depth(DEV));
        if(++held==6)key(SDLK_SPACE,0);
    }
    unsigned us=writes>130 && writes<234?23500:5400;
    if(writes==36 || writes==103 || writes==177 || writes==202 || writes==251 || writes==303){
        us+=(writes&1)?69000:79000;stalls++;
    }
    advance(us);
}
void __wrap_SDL_CloseAudioDevice(SDL_AudioDeviceID d) {
    assert(d==DEV && opened && writes==320 && held==6 && stalls==6 && scroll==404);
    OutputStats s=output_stats(d);
    assert(speeds[1] && speeds[2] && speeds[3] && speeds[4]);
    assert(pictures==writes+held+1 && writes==rates+checks && pulls>200);
    unsigned missed=starved+s.underruns,missing=shortfall+s.missing;
    printf("CHECK %s output. %u rate changes, %u ticks in %u active presentations, %u paused menu blocks, %u wheel events, %u silent guide frames, %u simulated stalls. %u device reads, %u reserve frames, %u matched, %u joins, %u underruns, %u missing frames.\n",
        speaker.callback?"callback":"queued",swaps,frames,rates,checks,scroll,held,stalls,pulls,s.continued,s.reconciled,s.joins,missed,missing);
    fflush(stdout);
    opened=0;
    if(!getenv("HD39_OBSERVE")){
        assert(!missed && !missing && s.assisted);
        puts("PASS reserve survived speed, device, scroll, pause and timing changes.");
    }
}
