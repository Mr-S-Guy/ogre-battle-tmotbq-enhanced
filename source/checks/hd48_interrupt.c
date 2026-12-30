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
const char *__real_osd_status(int);
static char status[80];
const char *__wrap_osd_status(int paused) {
    const char *s=__real_osd_status(paused);
    snprintf(status,sizeof status,"%s",s?s:"");
    return s;
}
static SDL_Joystick *stick;
typedef struct { const char *name; int vendor, product, type, south; } Profile;
static const Profile profiles[]={
    {"Xbox 360 Controller",0x045e,0x028e,SDL_CONTROLLER_TYPE_XBOX360,1},
    {"Xbox One Controller",0x045e,0x02ea,SDL_CONTROLLER_TYPE_XBOXONE,1},
    {"PS3 Controller",0x054c,0x0268,SDL_CONTROLLER_TYPE_PS3,1},
    {"PS4 Controller",0x054c,0x05c4,SDL_CONTROLLER_TYPE_PS4,1},
    {"DualSense Wireless Controller",0x054c,0x0ce6,SDL_CONTROLLER_TYPE_PS5,1},
    {"Nintendo Switch Pro Controller",0x057e,0x2009,SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO,0},
    {"Generic",0,0,SDL_CONTROLLER_TYPE_VIRTUAL,0}
};
static int index_of_stick;
static void attach(int profile) {
    const Profile *p=&profiles[profile];
    SDL_VirtualJoystickDesc v={.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION,
        .type=SDL_JOYSTICK_TYPE_GAMECONTROLLER,.naxes=SDL_CONTROLLER_AXIS_MAX,
        .nbuttons=SDL_CONTROLLER_BUTTON_MAX,.vendor_id=p->vendor,.product_id=p->product,.name=p->name};
    index_of_stick=SDL_JoystickAttachVirtualEx(&v);
    assert(index_of_stick>=0 && SDL_IsGameController(index_of_stick));
    assert((int)SDL_GameControllerTypeForIndex(index_of_stick)==p->type);
    stick=SDL_JoystickOpen(index_of_stick);
    assert(stick);
}

static SDL_Window *win;static int focused=1;
static unsigned runs, clicks;
static int cx=-500, cy=-500, strips;
static uint32_t strip_crc;
static uint32_t hash(const uint32_t *px,int n,uint32_t acc) {
    while(n--)acc=(acc^*px++)*16777619u;
    return acc;
}
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window *,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int i,Uint32 flags) {
    win=w;if(atoi(getenv("TEST"))>=4 && atoi(getenv("TEST"))<=6)attach(atoi(getenv("PROFILE")));
    SDL_SetWindowSize(w,1280,720);
    return __real_SDL_CreateRenderer(w,i,SDL_RENDERER_SOFTWARE);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void){return focused?win:NULL;}
SDL_Window *__wrap_SDL_GetMouseFocus(void){return focused?win:NULL;}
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

    int path=atoi(getenv("TEST"));
    if(path==0 && step==0)tap(SDLK_F5);
    if(path>=12 && path<=14){
        if(step==0)tap(SDLK_p);
        if(step==1)tap(path==12?SDLK_F7:SDLK_F5);
        if(step==3)assert(!strcmp(status,path==12?"PAUSED / NO STATE TO LOAD":
                          path==13?"PAUSED / STATE SAVE FAILED":"PAUSED / STATE SAVED"));
    }
    if(path==1 || path==9 || path==10 || path==11){
        if(step==0||step==6)tap(SDLK_p);
        if(step==3)assert(!strcmp(status,"PAUSED / STATE LOADED"));
        if(step==5)assert(!strcmp(status,"PAUSED / WIDESCREEN ON"));
        if(step==1) {
            if(path==9) {
                tap(SDLK_ESCAPE);tap(SDLK_DOWN);tap(SDLK_DOWN);tap(SDLK_RETURN);
                tap(SDLK_DOWN);tap(SDLK_RETURN);
            } else tap(SDLK_F7);
        }
        if(step==3||step==4)tap(SDLK_F8);
    }
    if(path>=2 && path<=8){
        if(step==0)tap(SDLK_4);
        if(step==1){
            if(stick)assert(SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_TRIGGERLEFT,32767)==0);
            else if(path==2)key(SDLK_SPACE,1);
            else if(path==3)tap(SDLK_ESCAPE);
            else if(path==8)tap(SDLK_p);
        }
        if(step==3||step==13){
            focused=(step==13);
            SDL_Event e={0};e.type=SDL_WINDOWEVENT;e.window.windowID=SDL_GetWindowID(win);
            e.window.event=focused?SDL_WINDOWEVENT_FOCUS_GAINED:SDL_WINDOWEVENT_FOCUS_LOST;
            assert(SDL_PushEvent(&e)>0);
        }
        if(step==14){
            if(stick)assert(SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_TRIGGERLEFT,-32768)==0);
            else if(path==2)key(SDLK_SPACE,0);
            else if(path==3)tap(SDLK_ESCAPE);
        }
        if(step==15 && path!=3 && path!=7)tap(SDLK_p);
    }
    if(step==16 && stick)SDL_JoystickClose(stick);
    if(step>=(path==0?2:(path==1||path>=9)?8:16)){
        SDL_Event e={0};e.type=SDL_QUIT;assert(SDL_PushEvent(&e)>0);
    }
}
