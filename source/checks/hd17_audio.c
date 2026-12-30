#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "platform/pacing.h"
#include "platform/audio_output.h"
#include "snes.h"
#include <SDL.h>
#include "ui/ui.h"
static SDL_Window *window;
static SDL_Joystick *pad;
static int stall,presents;
static int f,swaps,trigger,guide,batch,sim,queued;
static int frozen, holds,expected=1;
static int steady,combat,ticks=360,sub,composed;
static SDL_AudioDeviceID audio;
int __real_pace_runs_frame(const Pacing *);
int __wrap_pace_runs_frame(const Pacing *pace) {
    frozen=pace->guide_open;
    return __real_pace_runs_frame(pace);
}
int __real_pace_batch(const Pacing *,int);
int __wrap_pace_batch(const Pacing *pace,int rate) {
    batch=__real_pace_batch(pace,rate);
    assert(batch==expected);
    sub=0;
    return batch;
}
static void tick(void);
int __real_output_queue(SDL_AudioDeviceID,const void *,Uint32);
int __wrap_output_queue(SDL_AudioDeviceID device,const void *buf,Uint32 bytes) {
    assert(!frozen && bytes>=520*4 && bytes<=540*4);
    assert(sub==batch && !g_ppu_skip_render && composed==queued+1);
    audio=device;
    int rc=__real_output_queue(device,buf,bytes);
    assert(rc==0);
    ++queued;tick();
    return rc;
}
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window*,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window*w,int i,Uint32 flags){
    guide=getenv("HD19_LT")!=NULL;
    trigger=getenv("HD18_RT")!=NULL;
    steady=getenv("HD31_4X")!=NULL;
    combat=getenv("HD31_COMBAT")!=NULL;
    if (steady) {expected=4;ticks=combat?120:720;}
    stall=getenv("HD36_STALL")!=NULL;
    if(stall && steady && !combat)ticks=270;
    window=w;SDL_SetWindowSize(w,1280,720);
    SDL_VirtualJoystickDesc v={.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION,.type=SDL_JOYSTICK_TYPE_GAMECONTROLLER,.naxes=SDL_CONTROLLER_AXIS_MAX,.nbuttons=SDL_CONTROLLER_BUTTON_MAX,.vendor_id=0x045e,.product_id=0x02ea,.name="Xbox One Controller"};
    int idx=SDL_JoystickAttachVirtualEx(&v);assert(idx>=0);
    pad=SDL_JoystickOpen(idx); assert(pad);
    return __real_SDL_CreateRenderer(w,i,SDL_RENDERER_SOFTWARE);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void){return window;}
SDL_Window *__wrap_SDL_GetMouseFocus(void){return window;}
static void help(int down) {
    if (!(swaps&1)) {
        assert(!SDL_JoystickSetVirtualAxis(pad,SDL_CONTROLLER_AXIS_TRIGGERLEFT,down?22000:-32768));
    } else {
        SDL_Event e={.type=down?SDL_KEYDOWN:SDL_KEYUP};
        e.key.keysym.sym=SDLK_SPACE;
        assert(SDL_PushEvent(&e)>0);
    }
}
void __real_SDL_RenderPresent(SDL_Renderer*);
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    __real_SDL_RenderPresent(r);
    if (!frozen) {presents++;return;}
    assert(guide && f%30==6 && f==queued);
    assert(audio && SDL_GetAudioDeviceStatus(audio)==SDL_AUDIO_PAUSED && !output_depth(audio));
    if (++holds%6==0) help(0);
}
void __real_run_frame(void);
void __wrap_run_frame(void){
    if(!sub && stall) {
        int pause=queued==48?69:queued==107?79:queued==171?42:queued==221?54:0;
        if(pause)SDL_Delay(pause);
    }
    ++sub;
    assert(g_ppu_skip_render==(sub<batch));
    composed+=!g_ppu_skip_render;
    __real_run_frame();
    sim++;
}
static void tick(void) {
    f++;

    if (f>2){if(!combat)assert(ui_map_active());assert(ui_margin==71);}
    if (f%30==6){
        assert(SDL_GetWindowMouseRect(window));
        if(trigger) expected=expected%4+1;
        if (guide) help(1);
        else assert(!SDL_JoystickSetVirtualAxis(pad,trigger?SDL_CONTROLLER_AXIS_TRIGGERRIGHT:SDL_CONTROLLER_AXIS_RIGHTX,22000));
    }
    if (f%30==12){
        assert(!!SDL_GetWindowMouseRect(window)==(guide && (swaps&1)));
        if (guide) assert(SDL_GetAudioDeviceStatus(audio)==SDL_AUDIO_PLAYING);
        else assert(!SDL_JoystickSetVirtualAxis(pad,trigger?SDL_CONTROLLER_AXIS_TRIGGERRIGHT:SDL_CONTROLLER_AXIS_RIGHTX,trigger?-32768:0));
    }
    if (f%30==21){
        SDL_Event e={.type=SDL_MOUSEMOTION};e.motion.x=191+f/30;e.motion.y=107;e.motion.xrel=1;
        SDL_PushEvent(&e);swaps++;
    }
    if(f==ticks) {
        assert(swaps==ticks/30 && sim==(trigger ? 900 : steady?4*ticks:ticks));
        assert(holds==(guide ? 72 : 0));
        assert(queued==ticks && presents==ticks-1);
        printf("PASS 1280x720 wide %s, %d device changes, %d simulation frames, %d pictures, %d paused presentations, %d audio blocks.\n",combat?"combat":"battlefield",swaps,sim,composed,holds,queued);
        SDL_Event e={.type=SDL_QUIT};SDL_PushEvent(&e);
    }
}
