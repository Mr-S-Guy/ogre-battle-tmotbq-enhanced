// Isolate desktop routing into the rename editor. The game session is a stub.
// Build with hd49_desktop_names.sh, no campaign data required.
#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdio.h>
#include "core/snes.h"
#include "platform/pad_guide.h"
#include "platform/menu_pointer.h"
#include "platform/rename_ui.h"
#include "platform/guide_key.h"
static int editing,original,cancelled,erase,finish;
void ui_mouse_move(int x,int y){(void)x;(void)y;}
int rename_active(void){return editing;}
void rename_cancel(void){cancelled++;}
void rename_original(void){original++;}
void name_type(const char *s){
    if(!strcmp(s,"\b"))erase++;
    else if(!strcmp(s,"\n"))finish++;
    else assert(0);
}
static RenameUI ui;
static GuideKey guide;
static int press(SDL_Keycode k,int mod,int repeat){
    Uint8 blocked[SDL_NUM_SCANCODES]={0};
    SDL_Event e={.type=SDL_KEYDOWN};
    e.key.keysym.sym=k;e.key.keysym.mod=mod;e.key.repeat=repeat;
    e.key.keysym.scancode=SDL_GetScancodeFromKey(k);
    if(!desktop_keydown(&e.key,blocked,editing))return 1;
    if(mod)assert(blocked[e.key.keysym.scancode]);
    if(guide_key_event(&guide,&e,1,editing,0,0))return 1;
    return rename_event(&ui,&e,0,1);
}
int main(void){
    assert(!SDL_Init(SDL_INIT_VIDEO));
    SDL_Keycode edit=DESKTOP_MAC?SDLK_9:SDLK_F9;
    SDL_Keycode back=DESKTOP_MAC?SDLK_0:SDLK_F10;
    int mod=DESKTOP_MAC?KMOD_RGUI:0;
    ui.card.id=-1;
    press(edit,mod,0);assert(!ui.open);
    ui.card.id=10;
    press(edit,mod,0);assert(ui.open);
    editing=ui.typing=1;
    guide.down=guide.open=1;
    press(edit,mod,0);press(back,mod,0);
    assert(!original && !cancelled);
    guide_key_reset(&guide);
    press(edit,mod,0);press(edit,mod,1);assert(original==1);
    press(SDLK_BACKSPACE,0,0);assert(erase==1);
    press(SDLK_RETURN,0,0);press(SDLK_KP_ENTER,0,0);assert(finish==2);
    assert(press(SDLK_s,DESKTOP_MAC?KMOD_LGUI:KMOD_LCTRL,0));
    assert(press(SDLK_l,DESKTOP_MAC?KMOD_LGUI:KMOD_LCTRL,0));
    press(SDLK_9,0,0);press(SDLK_0,0,0);
    assert(original==1 && !cancelled);
    press(back,mod,0);assert(cancelled==1);
    SDL_Quit();
    printf("PASS desktop %d. Rename dispatch, locked card, guide hold, restore, repeat, erase, finish, suppressed save/load, digits and cancel.\n",HD_TEST_DESKTOP);
}
