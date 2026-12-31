// Virtual SDL profiles and real in-game prompts, plus independent process restarts.
#define __wrap_SDL_CreateRenderer legacy_renderer
#define __wrap_SDL_RenderPresent legacy_present
#include "hd17.c"
#undef __wrap_SDL_RenderPresent
#undef __wrap_SDL_CreateRenderer
#include "platform/paths.h"
#include "platform/savestate.h"
#include "platform/platform.h"
#include "game/names.h"
#include "game/name_session.h"
#include "platform/pause_menu.h"

static int last_rate,music,effects,w0,h0;
void __real_apu_playback(int,int,int);
void __wrap_apu_playback(int rate,int m,int fx) {
    last_rate=rate;music=m;effects=fx;
    __real_apu_playback(rate,m,fx);
}
SDL_AudioDeviceID __wrap_SDL_OpenAudioDevice(const char *n,int cap,const SDL_AudioSpec *w,SDL_AudioSpec *h,int flags) {
    // Actual device pacing is tested by hd17_audio.sh.
    return 0;
}
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int i,Uint32 flags) {
    SDL_GetWindowSize(w,&w0,&h0);
    if(atoi(getenv("SCENE"))<10)return legacy_renderer(w,i,flags);
    mode=atoi(getenv("SCENE"));window=w;device=1;
    attach(device);
    return __real_SDL_CreateRenderer(w,i,SDL_RENDERER_SOFTWARE);
}
static void check_layout(int type) {
    GuideRow select;
    for(size_t k=0;k<PAD_SHORTCUT_COUNT;k++) {
        assert(pad_shortcuts[k].action!=PAD_MENU);
        assert(pad_shortcuts[k].button!=SDL_CONTROLLER_BUTTON_B);
    }
    for(int i=0;i<GUIDE_PAGE_COUNT;i++) {
        GuideActions a=gd_pad_actions(type,i,&select);
        assert(a.count<=9 && a.count>0);
        GuideRow single=a.row[a.count-1];
        assert(single.button==SDL_CONTROLLER_BUTTON_BACK && !strcmp(single.label,"PAUSE MENU"));
        if(i==GUIDE_RENAME)assert(!strcmp(select.label,"CANCEL"));
        if(i==GUIDE_TITLE_BOTH)assert(!strcmp(select.label,"CHANGE"));
        if(i==GUIDE_SUBCOMMAND)assert(!strcmp(select.label,"MENU HELP"));
    }
    // A tap shorter than one event poll must still toggle exactly once.
    GamePad p={0};
    unsigned a=0;
    pad_buttons(&p,1u<<SDL_CONTROLLER_BUTTON_BACK,&a);
    pad_buttons(&p,0,&a);
    assert(a==PAD_MENU);
    a=0;
    pad_buttons(&p,1u<<SDL_CONTROLLER_BUTTON_BACK,&a);
    pad_axis(&p,SDL_CONTROLLER_AXIS_TRIGGERLEFT,30000);
    pad_buttons(&p,p.buttons,&a);
    assert(!a && p.select_pending);
}
static void shortcut(SDL_Renderer *r) {
    static int at;
    switch(steps) {
    case 1: check_layout(profiles[device].type);at=frames;BUTTON(BACK,1);break;
    case 2: case 3: assert(frames==at);break;
    case 4: assert(frames==at);BUTTON(BACK,0);break;
    case 5: assert(frames==at);key(SDLK_RETURN);break;
    case 6: assert(frames==at);BUTTON(BACK,1);break;
    case 7: assert(frames==at+1 && !g_joy[0]);break;
    case 8: assert(frames==at+2 && !g_joy[0]);BUTTON(BACK,0);break;
    case 9: at=frames;LT(1);break;
    case 10: assert(frames==at);BUTTON(BACK,1);break;
    case 11: assert(frames==at);BUTTON(BACK,0);break;
    case 12: assert(frames==at);LT(0);break;
    case 13: assert(frames==at+1 && g_joy[0]==0x2000);break;
    case 14: assert(!g_joy[0]);LT(1);BUTTON(BACK,1);break;
    case 15: assert(frames==at+2);LT(0);break;
    case 16: assert(frames==at+3 && g_joy[0]==0x2000);break;
    case 17: assert(!g_joy[0]);BUTTON(BACK,0);break;
    case 18: at=frames;LT(1);BUTTON(B,1);break;
    case 19: assert(frames==at);LT(0);break;
    case 20: assert(frames==at+1 && !g_joy[0]);BUTTON(B,0);break;
    case 21: assert(frames==at+2 && !g_joy[0]);break;
    case 22: LT(1);BUTTON(BACK,1);break;
    case 23: focused=0;break;
    case 24: focused=1;LT(0);BUTTON(BACK,0);break;
    case 25: assert(!g_joy[0]);key(SDLK_p);at=frames;break;
    case 26: BUTTON(BACK,1);break;
    case 27: BUTTON(BACK,0);break;
    case 28: BUTTON(BACK,1);break;
    case 29: assert(frames==at);BUTTON(BACK,0);key(SDLK_p);break;
    case 30: assert(frames==at+1 && !g_joy[0]);LT(1);break;
    case 31: BUTTON(B,1);break;
    case 32: BUTTON(B,0);break;
    case 33: assert(frames==at+1);LT(0);break;
    case 34: assert(frames==at+2 && !g_joy[0]);BUTTON(B,1);break;
    case 35: assert(g_joy[0]==(profiles[device].south?0x8000:0x0080));BUTTON(B,0);
        printf("PASS %s dedicated menu, subpage close, Select, unused combination in both release orders, normal face button, focus and prior pause.\n",profiles[device].name);
        finish();break;
    }
}
// Capture the painted Cancel prompt to test input changes while the mouse
// is still released for the controller. This texture is cached across frames.
static Uint32 cancel_prompt[20][78], keyboard_prompt[20][78];
static int captured;
// The HD38 overlay renderer rasterizes directly into locked textures at
// output resolution. Sample the same Cancel rectangle at design-space
// pixel centres while the texture is still writable, before SDL unlocks it.
static SDL_Texture *footer_target;
static const Uint8 *footer_pixels;
static int footer_w,footer_h,footer_pitch;
int __real_SDL_LockTexture(SDL_Texture *,const SDL_Rect *,void **,int *);
int __wrap_SDL_LockTexture(SDL_Texture *t,const SDL_Rect *area,void **pixels,int *pitch) {
    int rc=__real_SDL_LockTexture(t,area,pixels,pitch);
    if(rc || mode!=6 || area) return rc;
    float sx,sy;
    SDL_RenderGetScale(SDL_GetRenderer(window),&sx,&sy);
    int w=(int)(384*sx/2+.5f),h=(int)(88*sy/2+.5f);
    if(w>384*8)w=384*8;
    if(h>88*8)h=88*8;
    int tw,th;
    Uint32 fmt;
    if(!SDL_QueryTexture(t,&fmt,NULL,&tw,&th) && fmt==SDL_PIXELFORMAT_ARGB8888 && tw==w && th==h) {
        footer_target=t;
        footer_pixels=*pixels;
        footer_pitch=*pitch;
        footer_w=w;footer_h=h;
    }
    return rc;
}
void __real_SDL_UnlockTexture(SDL_Texture *);
void __wrap_SDL_UnlockTexture(SDL_Texture *t) {
    if(t==footer_target) {
        for(int y=0;y<20;y++)for(int x=0;x<78;x++) {
            int px=(2*(26+x)+1)*footer_w/(2*384);
            int py=(2*(52+y)+1)*footer_h/(2*88);
            memcpy(&cancel_prompt[y][x],footer_pixels+py*footer_pitch+4*px,4);
        }
        captured++;
        footer_target=NULL;
        footer_pixels=NULL;
    }
    __real_SDL_UnlockTexture(t);
}
static void rename_test(void) {
    static NameCard old;
    static int at;
    switch(steps) {
    case 4: assert(names_card(&old) && old.id>0); key(SDLK_F9);break;
    case 11:
        assert(rename_active() && captured);
        memcpy(keyboard_prompt,cancel_prompt,sizeof keyboard_prompt);
        at=frames;BUTTON(BACK,1);break;
    case 12: assert(frames==at && rename_active());BUTTON(BACK,0);break;
    case 13: BUTTON(BACK,1);break;
    case 14:
        assert(frames==at+1 && rename_active());
        assert(memcmp(keyboard_prompt,cancel_prompt,sizeof keyboard_prompt)!=0);
        BUTTON(BACK,0);key(SDLK_LSHIFT);break;
    case 15:
        assert(!memcmp(keyboard_prompt,cancel_prompt,sizeof keyboard_prompt));
        printf("PASS %s rename prompt switched from keyboard to gamepad and back.\n",profiles[device].name);
        break;
    case 16: LT(1);break;
    case 17: BUTTON(BACK,1);break;
    case 18: BUTTON(BACK,0);break;
    case 19: assert(rename_active());LT(0);break;
    case 24: {
        NameCard current;
        assert(!rename_active() && names_card(&current) && current.id==old.id);
        assert(!strcmp(current.name,old.name));
        printf("PASS %s rename draft survived menu. Select canceled it.\n",profiles[device].name);
        finish();break;
    }}
}
static void settings(void) {
    if (steps!=2 && steps!=4 && steps!=6) return;
    if (mode==10 && steps==2) {
        assert(!fs && ui_margin==0 && music==71 && effects==54 && last_rate==3);
        SDL_SetWindowSize(window,800,480);
        key(SDLK_ESCAPE);key(SDLK_RETURN);
        key(SDLK_LEFT);key(SDLK_DOWN);key(SDLK_RIGHT);key(SDLK_z);
        for(int i=0;i<3;i++)key(SDLK_DOWN); // Sounds to Speed
        key(SDLK_RETURN);key(SDLK_2);key(SDLK_DOWN);key(SDLK_3);
        key(SDLK_ESCAPE);key(SDLK_ESCAPE);
    } else if (mode==10 && steps==4) {
        assert(music==70 && effects==55 && last_rate==2);
        key(SDLK_F6);key(SDLK_F8);key(SDLK_F11);
    } else if (mode==10) {
        assert(fs && !ui_margin && !SDL_GetWindowMouseRect(window));
        puts("PASS first launch, HD30 import, Sounds, Speed, F6, F8, F11.");finish();
    } else if (mode==11) {
        assert(fs && !ui_margin && !SDL_GetWindowMouseRect(window) && w0==800 && h0==480);
        assert(music==70 && effects==55 && last_rate==2);
        PauseMenu m={0};pm_init(&m);assert(m.values[3]==3);
        puts("PASS second launch, restored both volumes, both speeds, display and mouse.");
        key(SDLK_F6);key(SDLK_F8);key(SDLK_F11);key(SDLK_4);
        BUTTON(DPAD_RIGHT,1);finish();
    } else if (mode==12) {
        assert(!fs && ui_margin>0 && SDL_GetWindowMouseRect(window));
        assert(music==70 && effects==55 && last_rate==4);
        puts("PASS third launch, restored windowed widescreen, mouse lock and hotkey speed.");
        finish();
    }
}
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    if (quit_sent) return;
    assert(steps<280);
    if (mode==5)shortcut(r);
    else if(mode==6)rename_test();
    else if(mode==7)native_map_keys();
    else if(mode==8 || mode==9)title_keys(r);
    else settings();
    steps++;
}
