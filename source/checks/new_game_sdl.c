// Check real frontend hover, click and answer handling. The dummy video
// driver uses a simulated desktop and receives logical SDL mouse events.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "game/wram.h"
#include "core/hooks.h"
#include "ui/ui.h"
static SDL_Window *window;
static int mode, row, age, selected=-1;
static int record(void) {
    selected=ram8(RAM_CHOICE_RESULT);
    return 0;
}
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window *,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int i,Uint32 flags) {
    window=w;
    mode=atoi(getenv("VIEW"));
    row=atoi(getenv("ROW"));
    hook_register(HOOK_KEY(4,0xF2C2,1,0),record,"answer");
    SDL_SetWindowSize(w,768,672);
    return __real_SDL_CreateRenderer(w,i,SDL_RENDERER_SOFTWARE);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void){return window;}
SDL_Window *__wrap_SDL_GetMouseFocus(void){return window;}
int __wrap_SDL_SetWindowFullscreen(SDL_Window *w,Uint32 flags) {
    SDL_SetWindowSize(w,flags?1920:768,flags?1080:672);
    return 0;
}
static void key(SDL_Keycode k) {
    SDL_Event e={.type=SDL_KEYDOWN};
    e.key.keysym.sym=k;
    assert(SDL_PushEvent(&e)>0);
}
void __real_SDL_RenderPresent(SDL_Renderer*);
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    __real_SDL_RenderPresent(r);
    age++;
    assert(age<54);
    if(age==2) {
        if(mode==1)key(SDLK_F11);
        if(mode==2){
            SDL_SetWindowSize(window,2560,1400);
            SDL_Event e={.type=SDL_WINDOWEVENT};
            e.window.event=SDL_WINDOWEVENT_MAXIMIZED;
            assert(SDL_PushEvent(&e)>0);
        }
    }
    if(age==5 || age==14) {
        assert(SDL_GetWindowMouseRect(window) && ui_dialog_active() && !ui_map_active());
        int w,h,lw,lh;
        SDL_GetRendererOutputSize(r,&w,&h);
        SDL_RenderGetLogicalSize(r,&lw,&lh);
        assert(lw==256+2*ui_margin && lh==224);
        assert(ui_margin==(mode==0?0:mode==1?71:77));
        assert(SDL_ShowCursor(SDL_QUERY)==SDL_DISABLE && ui_menu_sword());
        assert(w==(mode==0?768:mode==1?1920:2560));
        // Monitor coordinates at the center of the indicated game pixel.
        float x,y;
        int px=(int)(w*0.5f+(80.5f-128)*h/224);
        int py=(int)((159.5f+16*row)*h/224);
        SDL_RenderWindowToLogical(r,px,py,&x,&y);
        assert((int)x==80+ui_margin && (int)y==159+16*row);
        SDL_Event motion={.type=SDL_MOUSEMOTION};
        motion.motion.x=(int)x;motion.motion.y=(int)y;
        assert(SDL_PushEvent(&motion)>0);
        if(age==14) {
            assert(ram8(RAM_CHOICE_INDEX)==row);
            SDL_Event e={.type=SDL_MOUSEBUTTONDOWN};
            e.button.x=(int)x;e.button.y=(int)y;e.button.button=SDL_BUTTON_LEFT;
            assert(SDL_PushEvent(&e)>0);
        }
    }
    if(age==12 && getenv("SNAPSHOT"))key(SDLK_F12);
    if(age>14 && selected>=0) {
        assert(selected==row);
        printf("PASS display %d, pointed at row %d, game recorded row %d.\n",mode,row+1,selected+1);
        key(SDLK_ESCAPE);
        selected=-1;
    }
}
