// Exercise actual SDL input, the menu renderer and device simultaneously.
#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "snes.h"
#include "ui/ui.h"
static SDL_Window *window;
static int sim,paused,q,paint,events,injected;
static Uint64 total[3],start;
static unsigned char snapshot[sizeof g_wram];
static void key(SDL_Keycode k) {
    SDL_Event ev={.type=SDL_KEYDOWN};ev.key.keysym.sym=k;
    assert(SDL_PushEvent(&ev)==1);
}
static void wheel(int dir) {
    SDL_Event e={.type=SDL_MOUSEWHEEL};e.wheel.y=dir;
#if SDL_VERSION_ATLEAST(2,0,18)
    e.wheel.preciseY=(float)dir;
#endif
    events++;
    assert(SDL_PushEvent(&e)==1);
}
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window*,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int i,Uint32 flags) {
    window=w;
    int h=getenv("HEIGHT")?atoi(getenv("HEIGHT")):1440;
    SDL_SetWindowSize(w,h*16/9,h);
    return __real_SDL_CreateRenderer(w,i,SDL_RENDERER_SOFTWARE);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void){return window;}
SDL_Window *__wrap_SDL_GetMouseFocus(void){return window;}
void __real_run_frame(void);
void __wrap_run_frame(void){sim++;__real_run_frame();}
void __real_SDL_RenderPresent(SDL_Renderer *);
void __wrap_SDL_RenderPresent(SDL_Renderer *r){
    if(q==53 || q==159) {
        if(getenv("STALL")) {SDL_Delay(q==53?69:79);injected++;}
    }
    __real_SDL_RenderPresent(r);
    if(q>24 && q<=224)total[q<=124?0:1]+=SDL_GetPerformanceCounter()-start;
    paint++;
}
int __real_output_queue(SDL_AudioDeviceID,const void*,Uint32);
int __wrap_output_queue(SDL_AudioDeviceID d,const void *buf,Uint32 bytes) {
    int rc=__real_output_queue(d,buf,bytes);
    start=SDL_GetPerformanceCounter();
    assert(!rc && bytes>=520*4 && bytes<=((q>=20 && q<228)?19:1)*540*4);
    q++;
    if(q==20) {
        paused=sim;
        memcpy(snapshot,g_wram,sizeof g_wram);
        key(SDLK_ESCAPE);
    }
    if(q>20 && q<=228) {
        assert(sim==paused && !memcmp(snapshot,g_wram,sizeof g_wram));
        if(q==22){key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_RETURN);}
        if(q==123)key(SDLK_ESCAPE);
        if(q==124){key(SDLK_DOWN);key(SDLK_RETURN);}
        if((q>=24 && q<123) || (q>=125 && q<224))
            for(int j=0;j<4;j++)wheel((q/9)%2?1:-1);
        if(q==226 || q==228)key(SDLK_ESCAPE);
    }
    if(q==250) {
        assert(sim>paused && events==792);
        printf("PASS %d wheel events, %d render calls before final block, stalls=%d, mean cost %.3f / %.3f ms\n",
               events,paint,injected,total[0]*10./SDL_GetPerformanceFrequency(),total[1]*10./SDL_GetPerformanceFrequency());
        SDL_Event end={.type=SDL_QUIT};assert(SDL_PushEvent(&end)==1);
    }
    return rc;
}
