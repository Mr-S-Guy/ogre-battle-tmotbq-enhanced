// Exercise the real SDL event loop with virtual controllers. The driver,
// save-state fixture and all preferences are local to the regression run.
#define SDL_MAIN_HANDLED
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "snes.h"
#include "ui/ui.h"
#include "platform/paths.h"

typedef struct {const char *name; Uint16 vid,pid; SDL_GameControllerType type;} Profile;
static const Profile pads[]={
    {"Xbox One Controller",0x045e,0x02ea,SDL_CONTROLLER_TYPE_XBOXONE},
    {"DualSense Wireless Controller",0x054c,0x0ce6,SDL_CONTROLLER_TYPE_PS5},
    {"Nintendo Switch Pro Controller",0x057e,0x2009,SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO}
};
static SDL_Window *window;
static SDL_Joystick *pad;
static const Profile *profile;
static int step,ticks,stop_at,pass,drawn;
static Uint8 snapshot[sizeof g_wram];
static Uint32 card,hidden,shown,classes,previous,mouse_label,panel_hash;
static SDL_Rect panel;
#define CHECK(test) do { if(!(test)){fprintf(stderr,"Step %d, pass %d, line %d, failed %s\n",step,pass,__LINE__,#test);abort();} }while(0)

SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window *,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int i,Uint32 flags) {
    (void)flags;
    window=w;pass=atoi(getenv("TEST_PASS"));
    unsigned p=(unsigned)atoi(getenv("PAD_INDEX"));
    CHECK(p<SDL_arraysize(pads));profile=&pads[p];
    SDL_SetWindowSize(w,796,448);
    SDL_VirtualJoystickDesc desc={.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION,
        .type=SDL_JOYSTICK_TYPE_GAMECONTROLLER,.naxes=SDL_CONTROLLER_AXIS_MAX,
        .nbuttons=SDL_CONTROLLER_BUTTON_MAX,.vendor_id=profile->vid,
        .product_id=profile->pid,.name=profile->name};
    int idx=SDL_JoystickAttachVirtualEx(&desc);
    CHECK(idx>=0 && SDL_IsGameController(idx) && SDL_GameControllerTypeForIndex(idx)==profile->type);
    pad=SDL_JoystickOpen(idx);CHECK(pad);
    return __real_SDL_CreateRenderer(w,i,SDL_RENDERER_SOFTWARE);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void){return window;}
SDL_Window *__wrap_SDL_GetMouseFocus(void){return window;}
void __real_run_frame(void);
void __wrap_run_frame(void){ticks++;__real_run_frame();}

static void button(int b,int down){CHECK(SDL_JoystickSetVirtualButton(pad,b,down)==0);}
#define PRESS(b,d) button(SDL_CONTROLLER_BUTTON_##b,d)
static void trigger(int down){
    CHECK(SDL_JoystickSetVirtualAxis(pad,SDL_CONTROLLER_AXIS_TRIGGERRIGHT,down?32767:-32768)==0);
}
static void key(SDL_Keycode k){
    SDL_Event e={.type=SDL_KEYDOWN};e.key.keysym.sym=k;CHECK(SDL_PushEvent(&e)>0);
}
static void click(int x,int y){
    SDL_Event e={.type=SDL_MOUSEBUTTONDOWN};
    e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;CHECK(SDL_PushEvent(&e)>0);
    e.type=SDL_MOUSEBUTTONUP;CHECK(SDL_PushEvent(&e)>0);
}
static void finish(void){
    SDL_JoystickClose(pad);pad=NULL;
    SDL_Event e={.type=SDL_QUIT};CHECK(SDL_PushEvent(&e)>0);
}

// Use the real software-rendered pixels after each panel copy. Only the
// opaque interior is sampled. No screenshot or game data is retained.
static Uint32 pixels(SDL_Renderer *r,SDL_Rect d){
    static Uint32 data[796*448];
    SDL_Rect vp;SDL_RenderGetViewport(r,&vp);
    d.x+=vp.x+9;d.y+=vp.y+9;d.w-=18;d.h-=18;
    CHECK(d.x>=0 && d.y>=0 && d.x+d.w<=796 && d.y+d.h<=448);
    CHECK(!SDL_RenderReadPixels(r,&d,SDL_PIXELFORMAT_ARGB8888,data,d.w*4));
    Uint32 hash=1;int lit=0;
    for(int i=0;i<d.w*d.h;i++){hash=hash*33u+data[i];lit+=((data[i]>>16)&255)>160;}
    CHECK(lit>10);return hash;
}
int __real_SDL_RenderCopy(SDL_Renderer *,SDL_Texture *,const SDL_Rect *,const SDL_Rect *);
int __wrap_SDL_RenderCopy(SDL_Renderer *r,SDL_Texture *tex,const SDL_Rect *s,const SDL_Rect *d){
    int rc=__real_SDL_RenderCopy(r,tex,s,d);
    CHECK(!rc);
    if(!d || s)return rc;
    if(getenv("RECTS") && step<12)fprintf(stderr,"%d dst %d %d %d %d\n",step,d->x,d->y,d->w,d->h);
    if(d->w>260 && d->h>155){
        panel=*d;
        // Read before gd_blit restores the logical viewport and scale.
        if(pass && (step==15 || step==17 || step==25 || step==27))
            panel_hash=pixels(r,panel);
    }
    if(d->x==8 && d->y==8 && d->w==192 && d->h==68){
        CHECK(!drawn && panel.w && !SDL_HasIntersection(d,&panel));
        CHECK(panel.x>=0 && panel.y>=0 && panel.x+panel.w<=2*(256+2*ui_margin) && panel.y+panel.h<=448);
        card=pixels(r,*d);drawn++;
    }
    return rc;
}
static void remember_panel(void){
    // The first process writes only two checksums, used by the next boot
    // to verify the actual rendered state of the saved spoiler preference.
    char path[1200];paths_user_file(path,sizeof path,"card-test.txt");
    FILE *f=fopen(path,pass?"r":"w");CHECK(f);
    if(pass)CHECK(fscanf(f,"%u%u",&hidden,&shown)==2);
    else CHECK(fprintf(f,"%u %u\n",hidden,shown)>0);
    CHECK(!fclose(f));
}
void __real_SDL_RenderPresent(SDL_Renderer *);
void __wrap_SDL_RenderPresent(SDL_Renderer *r){
    if(!pad){__real_SDL_RenderPresent(r);return;}
    if(step==5){
        CHECK(!drawn && ticks>0);memcpy(snapshot,g_wram,sizeof snapshot);stop_at=ticks;
        PRESS(BACK,1);
    }
    if(step>5 && step<=(pass?34:32)) {
        CHECK(ticks==stop_at && !memcmp(snapshot,g_wram,sizeof snapshot));
        CHECK(drawn==1);
    }
    if(!pass) {
        if(step==6){CHECK(ui_margin==71);hidden=card;PRESS(BACK,0);}
        if(step==7){CHECK(card==hidden);PRESS(X,1);}
        if(step==8){shown=card;CHECK(shown!=hidden);}
        if(step>=8 && step<=32)CHECK(card==shown);
        if(step==31)PRESS(X,0);
        if(step==32){remember_panel();PRESS(BACK,1);}
        if(step==33){CHECK(!drawn && ticks>stop_at);PRESS(BACK,0);}
        if(step==34){printf("PASS %s reveal, held button, pause and resume.\n",profile->name);finish();}
    }else switch(step) {
    case 6:remember_panel();CHECK(card==shown);PRESS(BACK,0);break;
    case 7:PRESS(X,1);break;
    case 8:CHECK(card==hidden);PRESS(X,0);break;
    case 9:key(SDLK_F8);break;
    case 10:CHECK(!ui_margin);mouse_label=card;click(42,21);break;
    case 11:CHECK(card!=mouse_label);PRESS(DPAD_DOWN,1);break;
    case 12:CHECK(card==shown);PRESS(DPAD_DOWN,0);break;
    case 13:for(int i=0;i<4;i++)key(SDLK_DOWN);key(SDLK_RETURN);break; // Controls to Classes
    case 14:PRESS(DPAD_DOWN,1);break; // Knight
    case 15:classes=card;previous=panel_hash;PRESS(DPAD_DOWN,0);break;
    case 16:PRESS(X,1);break; // Parent should select Fighter, not hide the card.
    case 17:CHECK(card==classes && previous!=panel_hash);PRESS(X,0);break;
    case 18:trigger(1);break;
    case 19:CHECK(card!=classes);previous=card;break;
    case 20:CHECK(card==previous);trigger(0);break;
    case 21:trigger(1);break;
    case 22:CHECK(card==classes);trigger(0);break;
    case 23:key(SDLK_ESCAPE);key(SDLK_UP);key(SDLK_UP);key(SDLK_RETURN);break; // Speed
    case 24:PRESS(DPAD_DOWN,1);break;
    case 25:CHECK(card==shown);previous=panel_hash;PRESS(DPAD_DOWN,0);break;
    case 26:trigger(1);break;
    case 27:CHECK(card==shown && previous!=panel_hash);trigger(0);break;
    case 28:key(SDLK_ESCAPE);key(SDLK_F8);break;
    case 29:CHECK(ui_margin==71);click(42,21);break;
    case 30:PRESS(DPAD_DOWN,1);break;
    case 31:CHECK(card==hidden);PRESS(DPAD_DOWN,0);break;
    case 32:PRESS(X,1);break;
    case 33:CHECK(card==shown);PRESS(X,0);break;
    case 34:PRESS(X,1);break;
    case 35:CHECK(drawn && card==hidden && stop_at==ticks);PRESS(X,0);key(SDLK_ESCAPE);break;
    case 36:CHECK(!drawn && ticks>stop_at);break;
    case 37:printf("PASS %s restart, normal and wide clicks, Classes and Speed shortcuts, hide.\n",profile->name);finish();break;
    }
    CHECK(step<40);
    __real_SDL_RenderPresent(r);
    panel=(SDL_Rect){0};panel_hash=card=drawn=0;step++;
}
