// Run in a private --user directory. Queues real SDL events into the stock
// frontend. The dummy driver supplies no window or mouse focus on its own.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <assert.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "core/wide.h"
#include "ui/ui.h"
#include "res/png.h"
extern uint32_t g_framebuf[];
static SDL_Window *win;
static unsigned runs, clicks;
static int cx=-500, cy=-500, strips;
static uint32_t strip_crc;
static uint32_t hash(const uint32_t *px,int n,uint32_t acc) {
    while(n--)acc=(acc^*px++)*16777619u;
    return acc;
}
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window *,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int i,Uint32 flags) {
    win=w;
    SDL_SetWindowSize(w,1280,720);
    return __real_SDL_CreateRenderer(w,i,SDL_RENDERER_SOFTWARE);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void){return win;}
SDL_Window *__wrap_SDL_GetMouseFocus(void){return win;}
void __real_run_frame(void);
void __wrap_run_frame(void){runs++;__real_run_frame();}
void __real_ui_mouse_click(int,int,UiClick);
void __wrap_ui_mouse_click(int x,int y,UiClick b){
    cx=x;cy=y;clicks++;
    __real_ui_mouse_click(x,y,b);
}
int __real_SDL_UpdateTexture(SDL_Texture *,const SDL_Rect *,const void *,int);
int __wrap_SDL_UpdateTexture(SDL_Texture *t,const SDL_Rect *a,const void *p,int pitch){
    int w,h;SDL_QueryTexture(t,NULL,NULL,&w,&h);
    if(w==258 && h==224 && pitch==258*4){
        strip_crc=2166136261u;
        for(int y=0;y<h;y++){
            const uint32_t *row=(const uint32_t*)p+w*y;
            strip_crc=hash(row+128-ui_margin,ui_margin,strip_crc);
            strip_crc=hash(row+130,ui_margin,strip_crc);
        }
        strips++;
    }
    return __real_SDL_UpdateTexture(t,a,p,pitch);
}
static void key(SDL_Keycode k,int down) {
    SDL_Event e={0};e.type=down?SDL_KEYDOWN:SDL_KEYUP;e.key.windowID=SDL_GetWindowID(win);
    e.key.keysym.sym=k;e.key.keysym.scancode=SDL_GetScancodeFromKey(k);e.key.state=down?SDL_PRESSED:SDL_RELEASED;
    assert(SDL_PushEvent(&e)>0);
}
static void tap(SDL_Keycode k){key(k,1);key(k,0);}
static void click(SDL_Renderer *r,int x,int y) {
    int u,v;SDL_RenderLogicalToWindow(r,x+ui_margin+0.5f,y+0.5f,&u,&v);
    SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.windowID=SDL_GetWindowID(win);
    e.button.x=u;e.button.y=v;e.button.button=getenv("SIDE")?SDL_BUTTON_RIGHT:SDL_BUTTON_LEFT;e.button.state=SDL_PRESSED;
    assert(SDL_PushEvent(&e)>0);
    e.type=SDL_MOUSEBUTTONUP;e.button.state=SDL_RELEASED;assert(SDL_PushEvent(&e)>0);
}
void __real_SDL_RenderPresent(SDL_Renderer *);
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    static int n=0;
    int control=atoi(getenv("CONTROL")),seed=atoi(getenv("WARM")),space=atoi(getenv("SPACE"));
    int step=++n-seed;
    if(step<0){strips=0;__real_SDL_RenderPresent(r);return;}
    int w,h,lw,lh;SDL_GetRendererOutputSize(r,&w,&h);SDL_RenderGetLogicalSize(r,&lw,&lh);
    int ff=!!(SDL_GetWindowFlags(win)&SDL_WINDOW_FULLSCREEN);
    uint32_t center=hash(g_framebuf,256*224,2166136261u),sides=hash(wide_pixels[0],256*224,2166136261u);
#ifdef TEST_REPAINT
    center=hash(wide_center(),224*256,2166136261u);
#endif
    fprintf(stderr,"T %s %d %d %d %d %u %d %d %d %d %d %d %d %08x %08x %08x %d %d %d %u %d %d\n",
            getenv("NAME"),control,space,step,ff,runs,w,h,lw,lh,ui_margin,wide_rows,wide_stage_hud,center,sides,strips?strip_crc:0,strips,ui_world_active,ui_editor_active,clicks,cx,cy);
    if(getenv("PICTURES") && (step==1||step==3||step==4||step==5||step==10||step==11)){
        uint32_t *p=malloc(w*h*4);assert(p);assert(!SDL_RenderReadPixels(r,NULL,SDL_PIXELFORMAT_ARGB8888,p,w*4));
        char name[120];snprintf(name,sizeof name,"%s-%d-%d-%02d.png",getenv("NAME"),control,space,step);
        write_png(name,p,w,h);free(p);
    }
    strips=0;clicks=0;cx=cy=-500;
    __real_SDL_RenderPresent(r);
    switch(step){
      case 0:if(!control)tap(SDLK_F8);break;
      case 1:if(space)key(SDLK_SPACE,1);else tap(SDLK_ESCAPE);break;
      case 2:if(!control)tap(SDLK_F8);break;
      case 3:tap(SDLK_F11);break;
      case 4:tap(SDLK_F11);break;
      case 5:SDL_SetWindowSize(win,1120,896);break;
      case 6:SDL_SetWindowSize(win,1280,720);break;
      case 7:tap(SDLK_F8);break;
      case 8:tap(SDLK_F8);break;
      case 9:if(space)key(SDLK_SPACE,0);else tap(SDLK_ESCAPE);break;
      case 10:break;
      case 11:tap(SDLK_F8);break;
      case 12:tap(SDLK_F11);break;
      case 13:tap(SDLK_F8);break;
      case 14:tap(SDLK_F11);break;
      case 15:SDL_SetWindowSize(win,1120,896);break;
      case 16:SDL_SetWindowSize(win,1280,720);break;
      case 17:click(r,getenv("SIDE")?(space?-49:305):115,96);break;
      case 18:{SDL_Event e={.type=SDL_QUIT};assert(SDL_PushEvent(&e)>0);}break;
      default:if(step>20)abort();
    }
}
