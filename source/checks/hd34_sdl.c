// Exercise both attract sequences, buttons, menu back and near-end title playback.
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
static int q,sim,frozen;
static uint8_t mem[sizeof g_wram];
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
#include "game/guide_page.h"
extern const char *ui_owner;
static Uint8 held[SDL_NUM_SCANCODES];
const Uint8 *__wrap_SDL_GetKeyboardState(int *n) {
    if(n)*n=SDL_NUM_SCANCODES;
    return held;
}
int __wrap_output_queue(SDL_AudioDeviceID d,const void *buf,Uint32 bytes) {
    static int returned,token,audible,accepted;
    int rc=__real_output_queue(d,buf,bytes);
    int mode=atoi(getenv("MODE"));
    int title=mode==0,close=title?200:36;
    assert(!rc && ++q<620);
    if(q==12){
        assert(guide_opening && !!ui_title_choices==title);
        if(!title)assert(!strcmp(ui_owner,mode==1?"story scroll":"class showcase"));
        if(mode<3) {
            memcpy(mem,g_wram,sizeof mem);token=g_wram[0xd2];frozen=sim;
            key(SDLK_ESCAPE);
        } else if(mode==3)click(130,128);
        else held[SDL_SCANCODE_RETURN]=1;
    }
    if(mode<3 && q>12 && q<=close) {
        assert(sim==frozen && !memcmp(mem,g_wram,sizeof mem));
        if(q==14) {
            key(SDLK_RIGHT); // First entry of Field Guide
            key(SDLK_RETURN);key(SDLK_RETURN); // Reputation, Town preview
        }
        if(q>=close-2)key(SDLK_ESCAPE); // preview, guide, root
        if(title && q>=100) {
            unsigned level=0;
            for(unsigned k=0;k<bytes/2;k++)level+=abs(((const int16_t*)buf)[k]);
            if(level>10000)audible++;
        }
    }
    if(title && q==close+1) {
        assert(sim==frozen+1 && ui_title_choices && audible>=90);
        assert(g_wram[0xd2]!=token && g_wram[0xd2]==apu_read_port(3));
        assert(apu_read_port(0)==2 && g_wram[0x1c]<=2 && !g_wram[0x1d]);
    }
    if(q>(mode<3?close:12) && !returned && ui_title_choices) returned=q;
    if(returned && q==returned+45) {
        assert(ui_title_choices && guide_opening);
        held[SDL_SCANCODE_RETURN]=0;
        click(80,126);
    }
    if(returned && q>returned+45 && !guide_opening)accepted=1;
    if(accepted) {
        printf("PASS SDL %s, title choices responsive after %d ticks, fresh New Game click accepted\n",
            title?"music loop and three Esc levels":mode==1?"story menu":mode==2?"showcase menu":mode==3?"showcase mouse":"showcase held Start",
            returned-(mode<3?close:12));
        SDL_Event ev={.type=SDL_QUIT};SDL_PushEvent(&ev);
    }
    return rc;
}
