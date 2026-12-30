// HD3 input loop integration. Simulate focus and input with the SDL dummy driver.
#include <assert.h>
#include "ui/ui.h"
#define __wrap_SDL_CreateRenderer bench_renderer
#define run_frame fake_frame
#define main bench_main
#include "check.c"
#undef main
#undef run_frame
#undef __wrap_SDL_CreateRenderer
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window *,int,Uint32);
static int focused=1, under_mouse=1, step;
static SDL_Window *window;
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int i,Uint32 f) {
    window=w;SDL_SetWindowSize(w,1194,672);return __real_SDL_CreateRenderer(w,i,SDL_RENDERER_SOFTWARE);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void) { return focused ? window : NULL; }
SDL_Window *__wrap_SDL_GetMouseFocus(void) { return focused && under_mouse ? window : NULL; }
void baseline(const uint32_t *x,int s,uint32_t *y){abort();}
static void key(SDL_Keycode k) {
    SDL_Event e={.type=SDL_KEYDOWN};e.key.keysym.sym=k;
    assert(SDL_PushEvent(&e)>0);
}
static void motion(void) {
    SDL_Event e={.type=SDL_MOUSEMOTION};
    e.motion.x=126;e.motion.y=75;assert(SDL_PushEvent(&e)>0);
}
int __wrap_SDL_SetWindowFullscreen(SDL_Window *w,Uint32 flags){return 0;}
static void point(int x) {
    SDL_Event e={.type=SDL_MOUSEBUTTONDOWN};
    e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=110;
    assert(SDL_PushEvent(&e)>0);
}
void run_frame(void) {
    frame++;
    wide_rows=wide_capture?224:0;
    if(step==14 || step==15) {
        int x,y;
        assert(ui_peek_click(&x,&y,NULL) && x==(step==14?-71:326) && y==110);
        ui_take_any_click(NULL);
    }
    if (step>=19) {
        wide_rows=0;
        assert(!ui_peek_click(NULL,NULL,NULL));
        ui_begin_targets("options");
        ui_add_target(20,20,40,16,1);
        ui_pointer_frame();
        if (step==20 || step==21) ui_pointer_pixel(UI_POINTER_MENU,20,20,0xff334455);
    } else ui_begin_targets(step==9?"options":"map cursor");
}
void __real_SDL_RenderPresent(SDL_Renderer*);
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    __real_SDL_RenderPresent(r);
    assert(window);
    int active=!!SDL_GetWindowMouseRect(window);
    assert(SDL_ShowCursor(SDL_QUERY)==(active?SDL_DISABLE:SDL_ENABLE));
    int x,y,valid=ui_mouse_pos(&x,&y);
    switch(step++) {
    case 0: assert(active && !valid);motion();break;
    case 1: assert(active && valid);SDL_SetModState(KMOD_LALT);break;
    case 2: assert(active && !valid);SDL_SetModState(KMOD_NONE);motion();break;
    case 3: assert(active && valid);key(SDLK_F6);motion();break;
    case 4: assert(!active && valid);key(SDLK_F6);motion();break;
    case 5: assert(active && valid);focused=0;break;
    case 6: assert(!active && !valid);focused=1;motion();break;
    case 7: assert(active && valid);key(SDLK_p);break;
    case 8: assert(active && !valid);key(SDLK_p);motion();break;
    case 9: assert(active && valid && !ui_map_active());break;
    case 10:assert(active && valid);key(SDLK_F7);break;
    case 11:assert(active && !valid);motion();break;
    case 12:assert(active && valid);key(SDLK_F11);break;
    case 13:assert(ui_margin==71);point(0);break;
    case 14:assert(active && x==-71);point(397);break;
    case 15:assert(active && x==326);key(SDLK_F8);break;
    case 16:assert(!ui_margin);key(SDLK_F8);break;
    case 17:assert(ui_margin==71);key(SDLK_F11);break;
    case 18:assert(ui_margin==71);motion();break;
    case 19:assert(active && ui_menu_sword());SDL_ShowCursor(SDL_ENABLE);point(0);break;
    case 20:assert(active && ui_menu_sword());under_mouse=0;break;
    case 21:assert(active && !valid);under_mouse=1;key(SDLK_F6);break;
    case 22:assert(!active);key(SDLK_F8);break;
    case 23:assert(!active && !ui_margin);key(SDLK_F6);motion();break;
    case 24:{assert(active && valid);SDL_Event e={.type=SDL_QUIT};assert(SDL_PushEvent(&e)>0);break;}
    case 25:assert(!active && !valid);break;
    default:abort();
    }
}
int main(void) {
    paths_init(NULL,NULL);
    Options o={.hd_font=1,.scale=3};
    assert(frontend_run(&o)==0 && step==26);
    puts("PASS F6, cursor visibility, menu sword, focus loss, mouse leave, pause, menus, load, F11, F8, both edge clicks, inert sides and quit.");
    return 0;
}
