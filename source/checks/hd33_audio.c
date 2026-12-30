// Exercise the actual frontend queue, through ESC, the two sliders,
// manual replay, resumption and a fresh state round trip. No sample export.
#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "snes.h"
#include "ui/ui.h"
#include "platform/savestate.h"
#include "platform/paths.h"

static SDL_Window *window;
static int q,sim,frozen,level_checks;
void __real_apu_playback(int rate,int music,int fx);
void __wrap_apu_playback(int rate,int music,int fx) {
    // Check what reaches the gameplay mixer after closing the menu and
    // on a second launch, in addition to measuring the preview itself.
    if(q>=199 || getenv("HD35_RESTART")) {
        assert(music==50 && fx==0);
        ++level_checks;
    }
    __real_apu_playback(rate,music,fx);
}
static uint8_t original[5],mem[sizeof g_wram];
static uint64_t sum[9];
static void key(SDL_Keycode k){
    SDL_Event ev={.type=SDL_KEYDOWN};ev.key.keysym.sym=k;
    assert(SDL_PushEvent(&ev)>0);
}
static void click(int x,int y){
    SDL_Event ev={.type=SDL_MOUSEBUTTONDOWN};
    ev.button.x=x+ui_margin;ev.button.y=y;ev.button.button=SDL_BUTTON_LEFT;
    assert(SDL_PushEvent(&ev)>0);
    ev.type=SDL_MOUSEBUTTONUP;assert(SDL_PushEvent(&ev)>0);
}
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window*,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int i,Uint32 flags){
    window=w;SDL_SetWindowSize(w,1024,640);
    return __real_SDL_CreateRenderer(w,i,SDL_RENDERER_SOFTWARE);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void){return window;}
SDL_Window *__wrap_SDL_GetMouseFocus(void){return window;}
void __real_run_frame(void);
void __wrap_run_frame(void){++sim;__real_run_frame();}
int __real_output_queue(SDL_AudioDeviceID,const void*,Uint32);
int __wrap_output_queue(SDL_AudioDeviceID d,const void *buf,Uint32 n) {
    assert(n>=520*4 && n<=((q>=12 && q<199)?19:1)*540*4);
    int rc=__real_output_queue(d,buf,n);
    assert(!rc);
    ++q;
    if(getenv("HD35_RESTART")) {
        if(q==24) {
            assert(level_checks>=24 && sim>24);
            SDL_Event ev={.type=SDL_QUIT};SDL_PushEvent(&ev);
            puts("PASS saved music 50 and effects 0 reached the gameplay mixer on restart.");
        }
        return rc;
    }
    if(q==1)memcpy(original,g_wram+0x1659,5);
    assert(!memcmp(original,g_wram+0x1659,5));
    if(q>12 && q<=199) {
        assert(sim==frozen);
        assert(!memcmp(mem,g_wram,sizeof mem));
        int i=q<40?0:q<55?1:q<81?2:q<107?3:q<133?4:q<153?5:q<181?6:7;
        const int16_t *p=buf;
        for(unsigned k=0;k<n/2;k++)sum[i]+=abs(p[k]);
    }
    switch(q) {
    case 12: frozen=sim;memcpy(mem,g_wram,sizeof mem);key(SDLK_ESCAPE);break;
    case 15: key(SDLK_RETURN);break;
    case 39: click(28,94);break; // mute music
    case 54: click(116,145);break; // half effect
    case 80: click(204,145);break; // full effect
    case 106: key(SDLK_r);break; // repeat without moving
    case 132: click(28,145);break;
    case 135: key(SDLK_r);break; // muted preview
    case 152: click(116,94);break; // restore music to half
    case 180:
        key(SDLK_z);key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_DOWN);
        key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_RETURN);break;
    case 184: key(SDLK_4);key(SDLK_DOWN);key(SDLK_2);break;
    case 188: assert(history_save());break;
    case 198: case 199: key(SDLK_ESCAPE);break;
    case 205: {
        assert(sim==frozen+24 && level_checks>=6);
        fprintf(stderr,"menu levels");
        for(int j=0;j<8;j++)fprintf(stderr," %llu",(unsigned long long)sum[j]);
        fprintf(stderr,"\n");
        assert(sum[0] && !sum[1] && sum[2] && sum[3] && sum[4] && !sum[5] && sum[6] && sum[7]);
        assert(sum[2]*100/sum[3]>=49 && sum[2]*100/sum[3]<=50 && sum[3]==sum[4]);
        assert(history_load(0) && !memcmp(original,g_wram+0x1659,5));
        puts("PASS live menu music, mute and restore, SFX at 0/50/100, repeat, frozen WRAM and simulation, resume at 4x, Options preserved after reload");
        SDL_Event ev={.type=SDL_QUIT};SDL_PushEvent(&ev);
        break;
    }}
    return rc;
}
