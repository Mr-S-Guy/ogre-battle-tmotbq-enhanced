// Inject SDL keyboard events into the running frontend and retain the physical
// scancode state between polls. A consumed chord must not leak a joypad press
// when its modifier is released first. This is a simulated desktop test.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "core/snes.h"
#include "ui/ui.h"
#include "platform/paths.h"
#include "platform/desktop_keys.h"

static SDL_Window *window;
static Uint8 physical[SDL_NUM_SCANCODES];
static int step,done,frames,saves,loads,shots,toggles,full;
static int buttons,pan;
static const char *profile[]={"Windows","Linux","Mac"};
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window *,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int ix,Uint32 flags) {
    (void)flags;
    window=w;
    SDL_SetWindowSize(w,800,450);
    return __real_SDL_CreateRenderer(w,ix,SDL_RENDERER_SOFTWARE);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void) {return window;}
SDL_Window *__wrap_SDL_GetMouseFocus(void) {return window;}
const Uint8 *__wrap_SDL_GetKeyboardState(int *n) {
    if(n)*n=SDL_NUM_SCANCODES;
    return physical;
}
int __wrap_SDL_SetWindowFullscreen(SDL_Window *w,Uint32 flags) {
    assert(w==window);
    full=!!flags;
    toggles++;
    return 0;
}
int __real_history_save(void);
int __real_history_load(int slot);
int __wrap_history_save(void) {saves++;assert(__real_history_save());return 1;}
int __wrap_history_load(int slot) {loads++;assert(slot==0 && __real_history_load(slot));return 1;}
void __wrap_write_png(const char *path,const uint32_t *px,int w,int h) {
    assert(path && px && w>0 && h>0);
    shots++;
}
void __real_run_frame(void);
void __wrap_run_frame(void) {
    frames++;
    buttons|=g_joy[0];
    pan|=!!ui_pan_x || !!ui_pan_y;
    __real_run_frame();
}

static void key(SDL_Keycode k,SDL_Keymod mod,int down) {
    SDL_Event e={0};
    e.type=down?SDL_KEYDOWN:SDL_KEYUP;
    e.key.windowID=SDL_GetWindowID(window);
    e.key.keysym.scancode=SDL_GetScancodeFromKey(k);
    assert(e.key.keysym.scancode>0);
    e.key.keysym.sym=k;
    e.key.keysym.mod=mod;
    e.key.repeat=down && physical[e.key.keysym.scancode];
    e.key.state=physical[e.key.keysym.scancode]=down?SDL_PRESSED:SDL_RELEASED;
    SDL_SetModState(mod);
    assert(SDL_PushEvent(&e)==1);
}
static void tap(SDL_Keycode k,SDL_Keymod mod) {
    key(k,mod,1);key(k,KMOD_NONE,0);
}
static void check_settings(void) {
    char path[1400];
    int music,fx,map,combat;
    paths_user_file(path,sizeof path,"hd-settings.ini");
    FILE *f=fopen(path,"r");
    assert(f);
    assert(fscanf(f,"music=%d\neffects=%d\nmap=%d\ncombat=%d",&music,&fx,&map,&combat)==4);
    fclose(f);
    // A modified S must not move the pause-menu highlight down to Controls.
    // Only Music changes, by one step, and neither game speed is altered.
    assert(music==99 && fx==100 && map==3 && combat==1);
}
void __real_SDL_RenderPresent(SDL_Renderer *);
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    __real_SDL_RenderPresent(r);
    if(done)return;
    fprintf(stderr,"%s step %d ticks %d keys %04x pan %d\n",profile[HD_TEST_DESKTOP],step,frames,buttons,pan);
    if(step!=33 && step!=39)assert(!buttons && !pan);
    const SDL_Keymod save_mod=DESKTOP_MAC?KMOD_LGUI:KMOD_LCTRL;
    const SDL_Keycode display_key=DESKTOP_MAC?SDLK_f:SDLK_RETURN;
    const SDL_Keymod display_mod=DESKTOP_MAC?(KMOD_LGUI|KMOD_LCTRL):KMOD_LALT;
    switch(step++) {
    case 0:case 1:break;
    case 2:assert(ui_margin>0 && !full);tap(SDLK_F5,0);break;
    case 3:assert(saves==1);tap(SDLK_F7,0);break;
    case 4:assert(loads==1);key(SDLK_s,KMOD_LCTRL,1);break;
    case 5:assert(saves==2);SDL_SetModState(KMOD_NONE);break;
    case 6:key(SDLK_s,0,0);tap(SDLK_l,KMOD_LCTRL);break;
    case 7:assert(loads==2);tap(SDLK_s,save_mod);break;
    case 8:assert(saves==3);tap(SDLK_l,save_mod);break;
    case 9:assert(loads==3);tap(SDLK_F6,0);break;
    case 10:assert(!SDL_GetWindowMouseRect(window));tap(SDLK_F6,0);break;
    case 11:assert(SDL_GetWindowMouseRect(window));tap(SDLK_F8,0);break;
    case 12:assert(!ui_margin);tap(SDLK_F8,0);break;
    case 13:assert(ui_margin);tap(SDLK_F11,0);break;
    case 14:assert(full && toggles==1);tap(SDLK_F11,0);break;
    case 15:assert(!full && toggles==2);tap(SDLK_F12,0);break;
    case 16:assert(shots==1);tap(DESKTOP_MAC?SDLK_8:SDLK_F8,DESKTOP_MAC?KMOD_LGUI:0);break;
    case 17:assert(!ui_margin);tap(SDLK_F8,0);break;
    case 18:
        assert(ui_margin);
        if(DESKTOP_MAC || DESKTOP_LINUX)key(display_key,display_mod,1);
        else tap(SDLK_F11,0);
        break;
    case 19:
        assert(full && toggles==3 && frames);
        if(DESKTOP_MAC || DESKTOP_LINUX)key(display_key,0,1); // OS repeat after modifier release
        break;
    case 20:
        assert(frames);
        if(DESKTOP_MAC || DESKTOP_LINUX)key(display_key,0,0);
        tap(SDLK_F11,0);
        break;
    case 21:assert(!full && toggles==4);tap(SDLK_p,KMOD_LGUI);break;
    case 22:assert(frames && shots==1+DESKTOP_MAC);key(SDLK_SPACE,KMOD_LGUI,1);break;
    case 23:assert(frames);key(SDLK_SPACE,0,0);tap(SDLK_3,0);break;
    case 24:tap(SDLK_ESCAPE,0);break;
    case 25:assert(!frames);tap(SDLK_s,KMOD_LCTRL);tap(SDLK_1,KMOD_LGUI);break;
    case 26:assert(!frames);tap(SDLK_RETURN,0);break;
    case 27:assert(!frames);tap(SDLK_LEFT,0);break;
    case 28:assert(!frames);tap(SDLK_ESCAPE,0);break;
    case 29:assert(!frames);tap(SDLK_ESCAPE,0);break;
    case 30:check_settings();assert(saves==3 && loads==3);tap(SDLK_1,0);break;
    case 31:assert(frames);break;
    case 32:key(display_key,0,1);break;
    case 33:
        // Positive control: the unmodified key still reaches the game.
        assert(frames && (buttons&(DESKTOP_MAC?0x4000:0x1000)));
        key(display_key,0,0);
        break;
    case 34:
        tap(SDLK_s,KMOD_LCTRL|KMOD_RALT); // AltGr
        tap(SDLK_l,save_mod|KMOD_RSHIFT);
        key(SDLK_q,KMOD_LGUI,1);
        break;
    case 35:
        assert(saves==3 && loads==3);
        key(SDLK_q,0,0);
        tap(SDLK_6,KMOD_RGUI);
        break;
    case 36:
        assert(!!SDL_GetWindowMouseRect(window)==!DESKTOP_MAC);
        if(DESKTOP_MAC)tap(SDLK_6,KMOD_LGUI);
        key(SDLK_KP_ENTER,KMOD_RALT,1);
        break;
    case 37:
        assert(SDL_GetWindowMouseRect(window));
        assert(full==DESKTOP_LINUX && toggles==4+DESKTOP_LINUX);
        key(SDLK_KP_ENTER,0,0);
        if(DESKTOP_LINUX)tap(SDLK_KP_ENTER,KMOD_LALT);
        break;
    case 38:
        assert(!full && toggles==4+2*DESKTOP_LINUX);
        key(SDLK_KP_ENTER,0,1);
        break;
    case 39:assert(frames && buttons==0x1000);key(SDLK_KP_ENTER,0,0);break;
    case 40:{
        printf("PASS %s simulated keyboard. 41 steps. Save/load, F5-F8, F11/F12, display shortcuts, keypad, held modifiers, Esc navigation and settings.\n",profile[HD_TEST_DESKTOP]);
        SDL_Event e={.type=SDL_QUIT};assert(SDL_PushEvent(&e)==1);done=1;break;
    }
    default:assert(0);
    }
    frames=buttons=pan=0;
}
