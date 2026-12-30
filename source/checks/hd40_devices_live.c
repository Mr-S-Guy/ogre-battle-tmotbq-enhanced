// Exercise SDL's real dummy audio thread. Device notification events
// and one unavailable endpoint are injected. No microphone is opened.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include "platform/audio_output.h"
static SDL_Window *window;
static SDL_AudioDeviceID current;
static int step,opens,closes,failed,offline,first,frames,held;
static SDL_atomic_t callbacks,nonzero;
static SDL_AudioCallback game_read;
static void SDLCALL read_device(void *opaque, Uint8 *dst, int len) {
    game_read(opaque,dst,len);
    SDL_AtomicAdd(&callbacks,1);
    for(int i=0;i<len;i++) if(dst[i]) {SDL_AtomicAdd(&nonzero,1);break;}
}
SDL_AudioDeviceID __real_SDL_OpenAudioDevice(const char *,int,const SDL_AudioSpec *,SDL_AudioSpec *,int);
SDL_AudioDeviceID __wrap_SDL_OpenAudioDevice(const char *n,int cap,const SDL_AudioSpec *s,SDL_AudioSpec *out,int flags) {
    assert(!cap && s->callback && !current);
    if(offline) {failed++;return 0;}
    SDL_AudioSpec spec=*s;
    game_read=spec.callback;
    spec.callback=read_device;
    current=__real_SDL_OpenAudioDevice(n,cap,&spec,out,flags);
    assert(current && SDL_GetAudioDeviceStatus(current)==SDL_AUDIO_PAUSED);
    first=1;opens++;
    return current;
}
void __real_SDL_CloseAudioDevice(SDL_AudioDeviceID);
void __wrap_SDL_CloseAudioDevice(SDL_AudioDeviceID d) {
    assert(d==current && d);
    __real_SDL_CloseAudioDevice(d);
    closes++;current=0;
}
int __real_output_queue(SDL_AudioDeviceID,const void *,Uint32);
int __wrap_output_queue(SDL_AudioDeviceID d,const void *p,Uint32 n) {
    assert(current==d && d);
    if(first) {assert(!output_depth(d) && !output_balance(d));first=0;}
    if(getenv("HD40_TRACE")) {
        OutputStats s=output_stats(d);
        fprintf(stderr,"write=%d ms=%u balance=%d assisted=%u missing=%u\n",
                step,SDL_GetTicks(),output_balance(d),s.assisted,s.missing);
    }
    return __real_output_queue(d,p,n);
}
void __real_run_frame(void);
void __wrap_run_frame(void){frames++;__real_run_frame();}
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window *,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int i,Uint32 flags) {
    (void)flags;
    window=w;
    SDL_SetWindowSize(w,640,360);
    return __real_SDL_CreateRenderer(w,i,SDL_RENDERER_SOFTWARE);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void){return window;}
SDL_Window *__wrap_SDL_GetMouseFocus(void){return window;}
static void key(SDL_Keycode k) {
    SDL_Event ev={.type=SDL_KEYDOWN};
    ev.key.keysym.sym=k;
    assert(SDL_PushEvent(&ev)==1);
}
static void output(int add) {
    SDL_Event ev={.type=add?SDL_AUDIODEVICEADDED:SDL_AUDIODEVICEREMOVED};
    ev.adevice.which=add?0:current;
    assert(SDL_PushEvent(&ev)==1);
}
static void check_playing(void) {
    assert(current && SDL_GetAudioDeviceStatus(current)==SDL_AUDIO_PLAYING);
    assert(SDL_AtomicGet(&callbacks)>0);
}
void __real_SDL_RenderPresent(SDL_Renderer *);
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    __real_SDL_RenderPresent(r);
    switch(step++) {
    case 0:
        // Simulate attaching the first endpoint after a boot with no driver.
        assert(!current && !opens);
        assert(!SDL_setenv("SDL_AUDIODRIVER","dummy",1));output(1);
        break;
    case 1:assert(current && opens==1);break;
    case 20:check_playing();key(SDLK_4);output(0);break;
    case 21:assert(opens==2 && closes==1);break;
    case 45:check_playing();held=frames;key(SDLK_ESCAPE);key(SDLK_RETURN);break;
    case 52:check_playing();offline=1;output(0);break;
    case 53:assert(!current && closes==2 && failed);break;
    case 59:assert(!current && held==frames);offline=0;output(1);break;
    case 60:assert(opens==3 && !first && held==frames);key(SDLK_DOWN);key(SDLK_LEFT);break;
    case 85:
        check_playing();assert(held==frames);
        key(SDLK_ESCAPE);key(SDLK_ESCAPE);break;
    case 96:check_playing();assert(held<frames);key(SDLK_p);break;
    case 98:held=frames;output(0);break;
    case 105:
        assert(opens==4 && closes==3 && current && SDL_GetAudioDeviceStatus(current)==SDL_AUDIO_PAUSED);
        assert(first && held==frames && !output_depth(current));key(SDLK_p);break;
    case 120:check_playing();assert(held<frames);key(SDLK_1);break;
    case 138: {
        check_playing();
        int heard=SDL_AtomicGet(&nonzero);
        assert(heard>0);
        printf("PASS silent boot, 3 output removals, 4 live SDL opens, %d callback reads, %d nonzero reads\n",
               SDL_AtomicGet(&callbacks),heard);
        SDL_Event e={.type=SDL_QUIT};assert(SDL_PushEvent(&e)==1);break;
    }
    }
    assert(step<=140);
}
