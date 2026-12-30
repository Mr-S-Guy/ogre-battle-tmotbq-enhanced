// Link against the build's real entrypoint and SDL frontend. Test-only
// wrappers inject device failures and short, reproducible event sequences.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui/ui.h"
#include "platform/platform.h"

static SDL_Window *win;
static void tap(SDL_Keycode key);
static int safe, reset, device, presentations, renderer_tries, large_attempts;
static int music=-1,fx=-1,rate,first_rate,frames,saves;
static int test(const char *which) {return !strcmp(getenv("HD49_CASE"),which);}
int __real_frontend_run(const Options *);
int __wrap_frontend_run(const Options *o) {
    safe=o->safe_mode;
    reset=o->reset_settings;
    if (safe) assert(!o->hd_font && o->no_mods && o->scale==2 && !reset);
    if (reset) assert(!safe);
    return __real_frontend_run(o);
}
int __real_SDL_Init(Uint32);
int __wrap_SDL_Init(Uint32 flags) {
    if (test("video")) return SDL_SetError("test unavailable video");
    return __real_SDL_Init(flags);
}
int __real_SDL_InitSubSystem(Uint32);
int __wrap_SDL_InitSubSystem(Uint32 flags) {
    if (test("controller") && (flags&SDL_INIT_GAMECONTROLLER)) return SDL_SetError("test unavailable pads");
    if (test("silent") && (flags&SDL_INIT_AUDIO)) return SDL_SetError("test unavailable audio");
    return __real_SDL_InitSubSystem(flags);
}
SDL_Window *__real_SDL_CreateWindow(const char *,int,int,int,int,Uint32);
SDL_Window *__wrap_SDL_CreateWindow(const char *t,int x,int y,int w,int h,Uint32 f) {
    if (test("window")) {SDL_SetError("test window unavailable");return NULL;}
    if (safe) assert(w==512 && h==448 && !(f&(SDL_WINDOW_MAXIMIZED|SDL_WINDOW_FULLSCREEN)));
    return win=__real_SDL_CreateWindow(t,x,y,w,h,f);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void) {return win;}
SDL_Window *__wrap_SDL_GetMouseFocus(void) {return win;}
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window*,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int i,Uint32 flags) {
    assert(w==win);
    renderer_tries++;
    assert(renderer_tries<=2);
    int software=safe ? renderer_tries==1 : renderer_tries==2;
    assert(flags==(software?SDL_RENDERER_SOFTWARE:SDL_RENDERER_ACCELERATED));
    if (test("renderer") || (test("fallback") && renderer_tries==1)) {
        SDL_SetError("test failed renderer");return NULL;
    }
    if (test("pad")) {
        SDL_VirtualJoystickDesc v={.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION,
            .type=SDL_JOYSTICK_TYPE_GAMECONTROLLER,.naxes=SDL_CONTROLLER_AXIS_MAX,
            .nbuttons=SDL_CONTROLLER_BUTTON_MAX,.vendor_id=0x045e,.product_id=0x02ea,
            .name="Test profile must stay private"};
        device=SDL_JoystickAttachVirtualEx(&v);assert(device>=0);
    }
    if (test("links")) tap(SDLK_F12);
    return __real_SDL_CreateRenderer(w,i,SDL_RENDERER_SOFTWARE);
}
SDL_Texture *__real_SDL_CreateTexture(SDL_Renderer *,Uint32,int,int,int);
SDL_Texture *__wrap_SDL_CreateTexture(SDL_Renderer *r,Uint32 f,int a,int w,int h) {
    if (a==SDL_TEXTUREACCESS_STREAMING && w==256 && h==224) {
        if (test("texture") || (test("texture-retry") && renderer_tries==1)) {
            SDL_SetError("test base texture unavailable");return NULL;
        }
    }
    if (a==SDL_TEXTUREACCESS_STREAMING && w>256 && !(w%256) && w/256*224==h) {
        ++large_attempts;
        if (test("small")) { SDL_SetError("test 256px texture limit");return NULL; }
    }
    return __real_SDL_CreateTexture(r,f,a,w,h);
}
int __real_SDL_UpdateTexture(SDL_Texture *,const SDL_Rect *,const void *,int);
int __wrap_SDL_UpdateTexture(SDL_Texture *t,const SDL_Rect *a,const void *p,int pitch) {
    if (a && a->w==1 && a->h==1 && test("upload-retry") && renderer_tries==1)
        return SDL_SetError("test failed texture upload");
    return __real_SDL_UpdateTexture(t,a,p,pitch);
}
int __wrap_SDL_ShowSimpleMessageBox(Uint32 type,const char *title,const char *message,SDL_Window *parent) {
    (void)title;(void)parent;
    printf("Message %s %s\n",type==SDL_MESSAGEBOX_WARNING?"warning":"error",message);
    return 0;
}
void __real_apu_playback(int,int,int);
void __wrap_apu_playback(int r,int m,int e) {
    rate=r;music=m;fx=e;
    if(!frames++)first_rate=r;
    __real_apu_playback(r,m,e);
}
int __real_sram_save(void);
int __wrap_sram_save(void) {
    saves++;
    if (test("save")) return 0;
    return __real_sram_save();
}
int __real_sram_backup_failed(void);
int __wrap_sram_backup_failed(void) {
    if(test("backup"))return !!saves;
    return __real_sram_backup_failed();
}
static void tap(SDL_Keycode key) {
    SDL_Event ev={.type=SDL_KEYDOWN};
    ev.key.windowID=SDL_GetWindowID(win);
    ev.key.keysym.sym=key;ev.key.keysym.scancode=SDL_GetScancodeFromKey(key);ev.key.state=SDL_PRESSED;
    assert(SDL_PushEvent(&ev)>0);
    ev.type=SDL_KEYUP;ev.key.state=SDL_RELEASED;
    assert(SDL_PushEvent(&ev)>0);
}
void __real_SDL_RenderPresent(SDL_Renderer *);
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    __real_SDL_RenderPresent(r);
    presentations++;
    assert(presentations<20);
    if (presentations==1) {
        printf("First rate=%d music=%d effects=%d margin=%d tries=%d\n",first_rate,music,fx,ui_margin,renderer_tries);
        assert(first_rate);
        if (safe || reset) {
            assert(music==100 && fx==100 && rate==1);
            assert(!(SDL_GetWindowFlags(win)&(SDL_WINDOW_FULLSCREEN|SDL_WINDOW_MAXIMIZED)));
        }
        if (safe) {
            assert(!ui_margin && !large_attempts);
            SDL_SetWindowSize(win,960,540);
            tap(SDLK_F8);tap(SDLK_4);
        }
        if (test("ordinary")) assert(music==33 && fx==47);
        if (test("small")) assert(large_attempts>0 && large_attempts<=7);
        if (test("fallback") || test("texture-retry") || test("upload-retry")) assert(renderer_tries==2);
    }
    if (presentations==4) {
        if (safe) assert(ui_margin>0 && !large_attempts);
        if (test("safe-field"))assert(rate==4);
        if (test("small"))assert(large_attempts<=7);
        printf("Played %d frames\n",presentations);
        SDL_Event ev={.type=SDL_QUIT};
        assert(SDL_PushEvent(&ev)>0);
    }
}
