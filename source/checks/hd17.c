// Run the SDL frontend against real screens with virtual SDL controllers.
// No physical device, persistent user directory or cartridge code is needed.
#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "game/wram.h"
#include "platform/pacing.h"
#include "platform/paths.h"
static int fast, saves, loads;
// The continuous speed input was retired in HD30.
int __real_state_save(const char *);
int __real_state_load(const char *);
int __wrap_state_save(const char *path) {
    int ok=__real_state_save(path);
    saves+=ok;
    return ok;
}
int __wrap_state_load(const char *path) {
    int ok=__real_state_load(path);
    loads+=ok;
    return ok;
}
#ifdef HD17_STANDALONE
// The shortcuts use the rotating history, not direct state writes.
int __real_history_save(void);
int __real_history_load(int);
int __wrap_history_save(void) {
    int ok=__real_history_save();saves+=ok;return ok;
}
int __wrap_history_load(int slot) {
    int ok=__real_history_load(slot);loads+=ok;return ok;
}
#endif
#include "ui/ui.h"
extern const char *ui_owner;
static SDL_Window *window;
static SDL_Joystick *stick;
static int focused=1, inside=1, steps, frames, fs, paused_frame, mode, device, quit_sent;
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
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window*,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window*w,int i,Uint32 flags) {
    (void)flags;
    mode=atoi(getenv("SCENE")); device=atoi(getenv("PROFILE"));
    window=w;
    if (mode==5) SDL_SetWindowSize(w,1592,896);
    else if (mode==8 || mode==9) SDL_SetWindowSize(w,1024,896);
    else SDL_SetWindowSize(w,640,360);
    attach(device);
    return __real_SDL_CreateRenderer(w,i,SDL_RENDERER_SOFTWARE);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void){return focused ? window : NULL;}
SDL_Window *__wrap_SDL_GetMouseFocus(void){return focused && inside ? window : NULL;}
int __wrap_SDL_SetWindowFullscreen(SDL_Window *w,Uint32 flags) {
    assert(w==window);
    fs=!!flags;
    SDL_SetWindowSize(w,fs?960:640,fs?540:360);
    return 0;
}
static void press(int b,int down) {assert(SDL_JoystickSetVirtualButton(stick,b,down)==0);}
#define BUTTON(b,d) press(SDL_CONTROLLER_BUTTON_##b,d)
#define AXIS(a,v) assert(SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_##a,v)==0)
// SDL virtual joystick triggers span -32768..32767. The controller API
// remaps that to 0..32767. These macros specify released and full travel.
#define LT(down) AXIS(TRIGGERLEFT,(down)?32767:-32768)
#define RT(down) AXIS(TRIGGERRIGHT,(down)?32767:-32768)
static void motion(int x,int rel) {
    SDL_Event m={.type=SDL_MOUSEMOTION};
    m.motion.x=x; m.motion.y=76; m.motion.xrel=rel;
    assert(SDL_PushEvent(&m)>0);
}
static void key(SDL_Keycode k) {
    SDL_Event e={.type=SDL_KEYDOWN};
    e.key.keysym.sym=k;
    assert(SDL_PushEvent(&e)>0);
}
static void click(void) {
    SDL_Event e={.type=SDL_MOUSEBUTTONDOWN};
    e.button.x=193; e.button.y=97; e.button.button=SDL_BUTTON_LEFT;
    assert(SDL_PushEvent(&e)>0);
}
static void wheel(void) {
    SDL_Event e={.type=SDL_MOUSEWHEEL}; e.wheel.y=1;
    assert(SDL_PushEvent(&e)>0);
}
static void finish(void) {
    SDL_Event e={.type=SDL_QUIT}; assert(SDL_PushEvent(&e)>0); quit_sent=1;
}
static void check(int grabbed,int sword,int arrow) {
    int rect=!!SDL_GetWindowMouseRect(window), os=SDL_ShowCursor(SDL_QUERY);
    if (rect!=grabbed || ui_menu_sword()!=sword || os!=arrow) {
        fprintf(stderr,"Step %d (%s) grab/sword/arrow=%d%d%d, expected %d%d%d\n",
                steps,ui_owner,rect,ui_menu_sword(),os,grabbed,sword,arrow);
        abort();
    }
}
static void pad(void) { check(0,0,0); }
static void mouse(void) { check(1,1,0); }
static void released(void) { check(0,0,1); }
void __real_run_frame(void);
void __wrap_run_frame(void) {++frames; __real_run_frame();}

static void name_grid(void) {
    const Profile *p=&profiles[device];
    int confirm=p->south ? SDL_CONTROLLER_BUTTON_A : SDL_CONTROLLER_BUTTON_B;
    int cancel=p->south ? SDL_CONTROLLER_BUTTON_B : SDL_CONTROLLER_BUTTON_A;
    static int pos;
    if (steps>0 && steps<=43) pad();
    switch(steps) {
    case 0: mouse(); assert(!strcmp(ui_owner,"name entry")); pos=ram8(0x443);
        assert(ram8(0x440)==0 && ram8(0x4a0)==0); BUTTON(DPAD_RIGHT,1); break;
    case 2: BUTTON(DPAD_RIGHT,0); break;
    case 8: assert(ram8(0x440)==1); AXIS(LEFTY,24000); break;
    case 10: AXIS(LEFTY,0); break;
    case 16: assert(ram8(0x4a0)==1); press(confirm,1); break;
    case 17: assert(g_joy[0]==0x0080); press(confirm,0); break;
    case 29: assert(ram8(0x443)==pos+8); press(cancel,1); break;
    case 30: assert(g_joy[0]==0x8000); press(cancel,0); break;
    case 43: assert(ram8(0x443)==pos);
        printf("PASS %s, D-pad and stick moved the fairy, %s typed, %s deleted.\n",p->name,
               p->south?"bottom":"right",p->south?"right":"bottom");
        motion(71+52,1); break;
    case 44: mouse(); break;
    case 48: mouse(); assert(ram8(0x440)==0 && ram8(0x4a0)==0);
        assert(ui_visible_pointer()==UI_POINTER_NAME);
        finish(); break;
    }
}
static int rows_aligned(void) {
    UiTarget rows[]={{5,6,60,14,0},{5,19,60,14,1}};
    ui_list_fit(rows,2);
    return rows[0].y==9 && rows[0].h==13 && rows[1].y==22;
}
static void transitions(void) {
    int x,y;
    switch(steps) {
    case 0: mouse(); assert(ui_margin==71); AXIS(LEFTX,2100); AXIS(RIGHTY,-550); break;
    case 1: mouse(); AXIS(RIGHTY,-22000); break;
    case 2: pad(); assert(!g_joy[0]); motion(130,0); break; // synthetic mouse event
    case 3: pad(); motion(131,1); break;
    case 4: mouse(); AXIS(RIGHTY,-21800); break;
    case 5: mouse(); AXIS(RIGHTY,0); LT(1); break;
    case 6: pad(); BUTTON(Y,1); break;
    case 7: pad(); assert(!ui_margin && !g_joy[0]); break;
    case 8: pad(); assert(!ui_margin); LT(0); break;
    case 9: pad(); assert(!g_joy[0] && !ui_margin); BUTTON(Y,0); break;
    case 10: LT(1); break;
    case 11: BUTTON(Y,1); break;
    case 12: pad(); assert(ui_margin==71); BUTTON(Y,0); BUTTON(START,1); break;
    case 13: pad(); assert(fs && !g_joy[0]); BUTTON(START,0); break;
    case 14: pad(); BUTTON(START,1); break;
    case 15: pad(); assert(!fs); BUTTON(START,0); BUTTON(X,1); break;
    case 16: pad(); assert(!g_joy[0]); LT(0); motion(165,1); break;
    case 17: mouse(); assert(!g_joy[0] && ui_mouse_pos(&x,&y)); BUTTON(X,0); BUTTON(GUIDE,1); break;
    case 18: pad(); BUTTON(X,1); break;
    case 19: pad(); assert(!g_joy[0]); BUTTON(X,0); BUTTON(GUIDE,0); wheel(); break;
    case 20: mouse(); BUTTON(RIGHTSTICK,1); break;
    case 21: pad(); assert(!fast); BUTTON(RIGHTSTICK,0); inside=0; break;
    case 22: released(); inside=1; break;
    case 23: pad(); focused=0; motion(50,1); break;
    case 24: released(); focused=1; break;
    case 25: pad(); click(); break;
    case 26: mouse(); AXIS(TRIGGERLEFT,32767); break;
    case 27: pad(); assert(!g_joy[0] && !fast); LT(0); motion(166,1); break;
    case 28: mouse(); LT(1); break;
    case 29: pad(); paused_frame=frames; BUTTON(A,1); break;
    case 30: pad(); assert(paused_frame==frames); BUTTON(A,0); motion(210,1); break;
    case 31: mouse(); assert(paused_frame==frames); BUTTON(A,1); break;
    case 32: pad(); assert(frames==paused_frame && !g_joy[0]); LT(0); break;
    case 33: pad(); assert(frames>paused_frame && !g_joy[0]); BUTTON(A,0); key(SDLK_F6); break;
    case 34: released(); motion(136,1); break;
    case 35: released(); key(SDLK_F6); break;
    case 36: mouse(); assert(rows_aligned()); key(SDLK_F2); LT(1); break;
    case 37: pad(); assert(rows_aligned()); BUTTON(DPAD_UP,1); break;
    case 38: pad(); assert(!g_joy[0] && rows_aligned()); BUTTON(DPAD_UP,0); BUTTON(DPAD_DOWN,1); break;
    case 39: pad(); assert(!g_joy[0] && rows_aligned()); BUTTON(DPAD_DOWN,0); key(SDLK_F3); break;
    case 40: assert(rows_aligned()); key(SDLK_F3); break;
    case 41: assert(rows_aligned()); BUTTON(DPAD_DOWN,0); BUTTON(DPAD_LEFT,1); break;
    case 42: assert(!g_joy[0] && rows_aligned()); key(SDLK_F4); BUTTON(DPAD_LEFT,0); BUTTON(B,1); break;
    case 43: assert(!g_joy[0] && rows_aligned()); LT(0); key(SDLK_F12); motion(150,1); break;
    case 44: mouse(); assert(!g_joy[0]); BUTTON(B,0); SDL_JoystickClose(stick); assert(!SDL_JoystickDetachVirtual(index_of_stick)); break;
    case 45: mouse(); attach(4); break;
    case 46: mouse(); BUTTON(GUIDE,1); break;
    case 47: pad(); BUTTON(RIGHTSHOULDER,1); break;
    case 48: pad(); assert(!g_joy[0]); BUTTON(RIGHTSHOULDER,0); break;
    case 49: pad(); BUTTON(LEFTSHOULDER,1); break;
    case 50: pad(); assert(!g_joy[0]); BUTTON(LEFTSHOULDER,0); BUTTON(START,1); break;
    case 51: pad(); assert(fs && !g_joy[0]); BUTTON(START,0); BUTTON(GUIDE,0);
        puts("PASS intro, drift, LT shortcuts, held and released shortcuts, F6, F8, F11, pause, inert F2-F4 and former mouse shortcuts, F12 screenshot, hotplug, Guide, focus, motion, click, wheel.");
        finish(); break;
    }
}
static void menu_click(void) {
    SDL_Event e={.type=SDL_MOUSEBUTTONDOWN};
    e.button.x=ui_margin+109; e.button.y=105; e.button.button=SDL_BUTTON_LEFT;
    assert(SDL_PushEvent(&e)>0);
}
static void world_editor(void) {
    switch(steps) {
    case 25: mouse(); assert(ui_world_active && ui_margin==71);
        BUTTON(Y,1); LT(1); break;
    case 26: pad(); assert(!ui_margin && !g_joy[0]); LT(0); break;
    case 27: pad(); assert(!ui_margin && !g_joy[0]); BUTTON(Y,0); break;
    case 28: LT(1); BUTTON(Y,1); break;
    case 29: pad(); assert(ui_world_active && ui_margin==71);
        LT(0); BUTTON(Y,0); break;
    case 53: pad(); menu_click(); break;
    case 238: mouse(); assert(ui_editor_active && ui_margin==71);
        LT(1); BUTTON(Y,1); break;
    case 239: pad(); assert(ui_editor_active && !ui_margin); BUTTON(Y,0); break;
    case 240: pad(); BUTTON(Y,1); break;
    case 241: pad(); assert(ui_editor_active && ui_margin==71);
        BUTTON(Y,0); LT(0); motion(187,1); break;
    case 242: mouse(); assert(ui_editor_active);
        puts("PASS world and Edit Units toggles, simultaneous presses, staggered releases, click on mouse return and sword recovery.");
        finish(); break;
    }
}
static void stage(void) {
    int x,y;
    switch(steps) {
    case 0: check(1,0,0); assert(ui_map_active()); motion(397,1); break;
    case 1: assert(ui_mouse_pos(&x,&y) && x==326); LT(1); break;
    case 2: pad(); assert(!ui_mouse_pos(&x,&y)); BUTTON(Y,1); break;
    case 3: pad(); assert(!ui_margin); BUTTON(Y,0); break;
    case 4: BUTTON(Y,1); break;
    case 5: assert(ui_margin==71); BUTTON(Y,0); LT(0); break;
    case 6: pad(); motion(195,1); break;
    case 7: check(1,0,0); assert(ui_mouse_pos(&x,&y) && x==124 && ui_native_pointer);
        puts("PASS battlefield edge released, controller widescreen cycle, native map cursor only on return."); finish(); break;
    }
}
// RT cycles the map setting once per pull on the battlefield. Naming
// suppresses the shortcut to leave the saved map speed unchanged.
static int saved_speed(void) {
    char path[1250],line[120];
    paths_user_file(path,sizeof path,"hd-settings.ini");
    FILE *f=fopen(path,"r");
    if(!f)return 1;
    int map=0,combat=0;
    while(fgets(line,sizeof line,f)) {
        sscanf(line,"map=%d",&map);
        sscanf(line,"combat=%d",&combat);
    }
    fclose(f);
    assert(combat==1);
    return map;
}
static void trigger_test(void) {
    static int before_load, before_save, naming, previous;
    if(!steps) {
        naming=!strcmp(ui_owner,"name entry");
        assert(naming || ui_map_active());
    }
    int expected=naming || steps<6?1:steps<23?2:steps<26?3:4;
    int frozen=steps==12 || steps==13 || steps==16 || steps==17 || steps==20;
    assert(saved_speed()==expected && frames-previous==(frozen?0:expected));
    previous=frames;
    if(steps<=1 || steps==25 || steps==28) {
        assert(SDL_GetWindowMouseRect(window) && SDL_ShowCursor(SDL_QUERY)==SDL_DISABLE);
        if(naming)mouse();
    }
    if (steps>1 && steps<25) pad();
    switch(steps) {
    case 0: before_load=loads; before_save=saves;
        AXIS(TRIGGERRIGHT,-27000); AXIS(TRIGGERLEFT,-27000); break;
    case 1: assert(!g_joy[0]);
        BUTTON(RIGHTSTICK,1); BUTTON(LEFTSTICK,1); break;
    case 2: assert(!fast && !g_joy[0]); BUTTON(Y,1); break;
    case 3: assert(!fast && g_joy[0]==0x0040 && ui_margin==71);
        BUTTON(Y,0); BUTTON(LEFTSTICK,0); BUTTON(RIGHTSTICK,0);
        BUTTON(LEFTSHOULDER,1); break;
    case 4: assert(g_joy[0]==0x0020 && !fast);
        BUTTON(LEFTSHOULDER,0); BUTTON(RIGHTSHOULDER,1); break;
    case 5: assert(g_joy[0]==0x0010 && !fast && saves==before_save && loads==before_load);
        BUTTON(RIGHTSHOULDER,0); AXIS(TRIGGERRIGHT,-12500); break;
    case 6: assert(!g_joy[0]); RT(1); break;
    case 7: assert(!g_joy[0]); BUTTON(DPAD_RIGHT,1); break;
    case 8: assert(g_joy[0]==0x0100); BUTTON(DPAD_RIGHT,0);
        AXIS(TRIGGERRIGHT,-20500); break;
    case 9: assert(!g_joy[0]); AXIS(TRIGGERRIGHT,-27000); break;
    case 10: assert(!fast && !g_joy[0]); AXIS(TRIGGERRIGHT,-20500); break;
    case 11: assert(!fast && !g_joy[0]); RT(0); AXIS(TRIGGERLEFT,-12500); break;
    case 12: assert(!fast && !g_joy[0]); AXIS(TRIGGERLEFT,-20500); BUTTON(Y,1); break;
    case 13: assert(!ui_margin && !g_joy[0]); LT(0); break;
    case 14: assert(!ui_margin && !g_joy[0]); BUTTON(Y,0); break;
    case 15: BUTTON(Y,1); LT(1); break;
    case 16: assert(ui_margin==71 && !g_joy[0]); BUTTON(Y,0); BUTTON(RIGHTSHOULDER,1); break;
    case 17: assert(saves==before_save+1 && loads==before_load && !g_joy[0]); LT(0); break;
    case 18: assert(!g_joy[0] && saves==before_save+1); BUTTON(RIGHTSHOULDER,0); break;
    case 19: LT(1); BUTTON(LEFTSHOULDER,1); break;
    case 20: assert(!g_joy[0] && loads==before_load+1); LT(0); break;
    case 21: assert(!g_joy[0] && loads==before_load+1); BUTTON(LEFTSHOULDER,0); break;
    case 22: RT(1); break;
    case 23: assert(!g_joy[0]); RT(0); break;
    case 24: assert(!fast && !g_joy[0]); motion(151,1); break;
    case 25: RT(1); break;
    case 26: pad(); SDL_JoystickClose(stick);
        assert(!SDL_JoystickDetachVirtual(index_of_stick)); break;
    case 27: assert(!fast && !g_joy[0]); motion(154,1); break;
    case 28:
        printf("PASS %s trigger travel, %s, no stick shortcuts, L/R, LT wide and save/load, disconnect and mouse return.\n",
            profiles[device].name,naming?"RT suppressed while naming":"RT speed steps");
        finish(); break;
    }
}
// Inspect the game window just before the software renderer presents it.
// The same framebuffer is also useful for optional per-platform previews.
#include "res/png.h"
#include "platform/pad_guide.h"
static int screenshots;
void __real_write_png(const char *, const uint32_t *,int,int);
void __wrap_write_png(const char *path, const uint32_t *px, int width, int height) {
    if (mode==5 && strstr(path,"ogre_shot_")) {
        // The keyboard F12 command should only capture gameplay, even when
        // the modifier and guide have been up for several frames.
        int gold=0;
        for (int i=0;i<width*height;i++) gold+=((px[i]&0xffffff)==0xffffca);
        assert(gold<width/4);
        ++screenshots;
    }
    __real_write_png(path,px,width,height);
}
static void guide_inspect_page(SDL_Renderer *r, int profile, Uint32 held, int context) {
    enum { H=896, Y=((224-GD_H/2)/2)*4 };
    int W=mode==5?1592:1024, X=(W-GD_W*2)/2;
    static uint32_t pixels[H*1592];
    static GuideCanvas ref;
    int w,h;
    assert(SDL_GetRendererOutputSize(r,&w,&h)==0 && w==W && h==H);
    assert(!SDL_RenderReadPixels(r,NULL,SDL_PIXELFORMAT_ARGB8888,pixels,W*4));
    assert(ui_margin==(mode==5?71:0));
    int gold=0;
    for (int x=X+20;x<X+956;x++) gold+=((pixels[W*(Y+6)+x]&0xffffff)==0xffffca);
    if (profile<0) { assert(gold<50); return; }
    assert(gold>=930);
    static uint32_t expected[GD_TH*GD_TW*4];
    if(profile==7) gd_keyboard_layout(&ref,context);
    else gd_pad_layout(&ref,profiles[profile].type,held,context);
    gd_raster(&ref,GD_TW,GD_TH,expected,2*GD_TW,2*GD_TW,2*GD_TH);
    for (int y=0;y<2*GD_TH;y++) for (int x=0;x<2*GD_TW;x++) {
        uint32_t target=expected[y*2*GD_TW+x];
        if ((target>>24)==255) {
            uint32_t pixel=pixels[(Y+y)*W+X+x];
            assert(((pixel^target)&0xffffff)==0);
        }
    }
    const char *dir=getenv("HD19_CAPTURES");
    if (dir && (steps==3 || steps==5 || steps==8)) {
        char path[1200];
        snprintf(path,sizeof path,"%s/pad-%d-%d.png",dir,device,steps);
        write_png(path,pixels,W,H);
    }
}
static void guide_inspect(SDL_Renderer *r, int profile, Uint32 held) {
    int expected=ui_title_choices;
    if (mode==5 && steps>=5 && steps<=9) expected=GUIDE_PLAY|GUIDE_PAUSED;
    if ((mode==8 || mode==9) && steps>=140) {
        assert(!guide_opening);
        expected=GUIDE_WAIT;
    }
    guide_inspect_page(r,profile,held,expected);
}
static void guide_case(SDL_Renderer *r) {
    static int f,first_idx,second;
    static SDL_Joystick *first;
    switch(steps) {
    case 0: guide_inspect(r,-1,0); AXIS(TRIGGERLEFT,-27000); break;
    case 1: guide_inspect(r,-1,0); f=frames; LT(1); break;
    case 2: pad(); assert(frames==f); guide_inspect(r,device,0); break;
    case 3: assert(frames==f); guide_inspect(r,device,0); BUTTON(B,1); break;
    case 4: assert(!screenshots && !g_joy[0]); guide_inspect(r,device,0);
        BUTTON(B,0); key(SDLK_F12); BUTTON(A,1); break;
    case 5: assert(screenshots==1); guide_inspect(r,device,1u<<SDL_CONTROLLER_BUTTON_A); f=frames; BUTTON(A,0); break;
    case 6: assert(f==frames); guide_inspect(r,device,0); LT(0); break;
    case 7: assert(f==frames); guide_inspect(r,-1,0); LT(1); BUTTON(DPAD_UP,1); break;
    case 8: guide_inspect(r,device,1u<<SDL_CONTROLLER_BUTTON_DPAD_UP);
        BUTTON(DPAD_UP,0); BUTTON(DPAD_LEFT,1); break;
    case 9: guide_inspect(r,device,1u<<SDL_CONTROLLER_BUTTON_DPAD_LEFT);
        BUTTON(DPAD_LEFT,0); BUTTON(A,1); break;
    case 10: assert(frames==f); BUTTON(A,0); LT(0); focused=0; break;
    case 11: assert(frames>f); f=frames; guide_inspect(r,-1,0); focused=1;
        // After focus loss a fresh trigger is required to open the guide.
        { SDL_Event e={.type=SDL_WINDOWEVENT};e.window.event=SDL_WINDOWEVENT_FOCUS_GAINED;assert(SDL_PushEvent(&e)>0); }
        LT(1);break;
    case 12: guide_inspect(r,device,0);
        { SDL_Event e={.type=SDL_RENDER_DEVICE_RESET};assert(SDL_PushEvent(&e)>0); } break;
    case 13: guide_inspect(r,device,0);
        first_idx=index_of_stick; first=stick; second=device==5 ? 4 : 5; attach(second); break;
    case 14: guide_inspect(r,device,0); LT(1); break;
    case 15: guide_inspect(r,second,0); LT(0); break;
    case 16: guide_inspect(r,device,0); LT(1); break;
    case 17: guide_inspect(r,second,0); SDL_JoystickClose(stick);
        assert(!SDL_JoystickDetachVirtual(index_of_stick)); break;
    case 18: assert(frames==f); guide_inspect(r,device,0); SDL_JoystickClose(first);
        assert(!SDL_JoystickDetachVirtual(first_idx)); break;
    case 19: guide_inspect(r,-1,0); assert(screenshots==1 && frames>f);
        printf("PASS %s guide pixels, trigger travel, running and paused, highlights, inert old combo, clean F12 screenshot, focus, renderer reset, two pads and unplug.\n",profiles[device].name);
        finish(); break;
    }
}
// Feed the normal controller buttons through SDL on the army_route
// battlefield. Positions are SDL's south/east/west/north, including Pro.
static void guide_map_actions(void) {
    static int cx,cy,origin,panned;
    int cancel=profiles[device].south ? SDL_CONTROLLER_BUTTON_B : SDL_CONTROLLER_BUTTON_A;
    if (steps==0) assert(ui_map_active() && ui_margin==71);
    switch(steps) {
    case 1: cx=ram16(0x14de);cy=ram16(0x14e0);origin=ram16(0x7c);
        BUTTON(X,1);break;
    case 3: assert(g_joy[0]==0x4000); BUTTON(DPAD_RIGHT,1); break;
    case 14: assert(g_joy[0]==0x4100);
        panned=ram16(0x7c);assert(panned>origin);
        assert(ram16(0x14de)==cx && ram16(0x14e0)==cy);
        BUTTON(DPAD_RIGHT,0);AXIS(LEFTX,-24500);break;
    case 24: assert(g_joy[0]==0x4200 && ram16(0x7c)<panned);
        assert(ram16(0x14de)==cx && ram16(0x14e0)==cy);
        AXIS(LEFTX,0);BUTTON(X,0); break;
    case 29: assert(ram16(0x14bb)==0x80); BUTTON(RIGHTSHOULDER,1);break;
    case 37: assert(g_joy[0]==0x10); BUTTON(RIGHTSHOULDER,0);break;
    case 85: assert(ram16(0x14bb)==0x180); BUTTON(RIGHTSHOULDER,1);break;
    case 97: BUTTON(RIGHTSHOULDER,0);break;
    case 146: assert(ram16(0x14bb)==0x80);BUTTON(LEFTSHOULDER,1);break;
    case 157: assert(g_joy[0]==0x20);BUTTON(LEFTSHOULDER,0);break;
    case 182: // Window header for the list of deployed units in this state.
        assert(ram16(0x600)==0x120f && ram16(0x602)==0x24a0);
        press(cancel,1);break;
    case 192: press(cancel,0);break;
    case 220: assert(ui_map_active());BUTTON(Y,1);break;
    case 230: assert(g_joy[0]==0x40); BUTTON(Y,0);break;
    case 259: // The map menu contains the six commands beginning with Deploy.
        assert(ram8(0x420)==0x16 && ram8(0x424)==6 && ram8(0x4b2)==9);
        printf("PASS %s map menu, pan with D-pad and left stick without sword movement, deployed units, zoom out and back.\n",profiles[device].name);
        finish();break;
    }
}

// Start is the game's tactical pause, distinct from the port's full
// pause. The map clock stops but the cursor and command menus still work.
static void native_map_keys(void) {
    static int clock,cursor;
    switch (steps) {
    case 1: assert(ui_map_active() && !ram8(0x14eb)); BUTTON(START,1); break;
    case 10: assert(g_joy[0]==0x1000 && ram8(0x14eb)==1); BUTTON(START,0);
        clock=ram16(0x1571); cursor=ram16(0x14de); BUTTON(DPAD_RIGHT,1); break;
    case 24: assert(ram16(0x14de)>cursor); BUTTON(DPAD_RIGHT,0); break;
    case 44: assert(ram16(0x1571)==clock); BUTTON(START,1); break;
    case 55: assert(!ram8(0x14eb)); BUTTON(START,0); break;
    case 82: assert(ram16(0x1571)!=clock); BUTTON(Y,1); break;
    case 92: BUTTON(Y,0); break;
    case 124: assert(ram8(0x424)==6 && !strcmp(ui_owner,"widget menu"));
        LT(1); break;
    case 125: BUTTON(BACK,1); break;
    case 127: BUTTON(BACK,0); break;
    case 128: LT(0); break;
    case 129: assert(g_joy[0]==0x2000); break;
    case 130: assert(!g_joy[0]); break;
    case 258:
        assert(!ram8(0x3b2) && !strcmp(ui_owner,"message window: close"));
        printf("PASS %s Start stops the clock, cursor still moves, Start resumes, Select opens Deploy Unit help.\n",profiles[device].name);
        finish(); break;
    }
}

// Use the actual title poll, with and without a temporary Continue save.
// Extract the guide from the SDL output while the trigger is held.
static void title_keys(SDL_Renderer *r) {
    int saved=mode==8;
    switch(steps) {
    case 3: assert(ui_title_choices==1+saved && ram8(0x18)==saved); LT(1); break;
    case 6: assert(ui_title_choices==1+saved);
        guide_inspect(r,device,0); LT(0); break;
    case 9: LT(1); break;
    case 10: BUTTON(BACK,1); break;
    case 11: BUTTON(BACK,0); break;
    case 12: LT(0); break;
    case 13: assert(g_joy[0]==0x2000); break;
    case 14: assert(!g_joy[0]); break;
    case 52: assert(ui_title_choices==1+saved && ram8(0x18)==0); LT(1); BUTTON(BACK,1); break;
    case 54: LT(0); break;
    case 55: assert(g_joy[0]==0x2000); break;
    case 57: assert(!g_joy[0]); BUTTON(BACK,0); break;
    case 97: assert(ram8(0x18)==saved && ui_title_choices==1+saved); BUTTON(START,1); break;
    case 103: assert(g_joy[0]==0x1000); BUTTON(START,0); break;
    case 140: assert(!ui_title_choices);
        // Reopen with identical held buttons to check guide cache invalidation.
        LT(1); break;
    case 144: assert(!ui_title_choices); guide_inspect(r,device,0); LT(0);
        printf("PASS %s title %s Continue, Select availability, Start accepts choice, guide refreshes.\n",
            profiles[device].name,saved?"with":"without");
        finish(); break;
    }
}

void __real_SDL_RenderPresent(SDL_Renderer*);
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    if (mode==5 && !quit_sent) {
        guide_case(r); __real_SDL_RenderPresent(r);
        assert(++steps<25);
        return;
    }
    if ((mode==8 || mode==9) && !quit_sent) {
        title_keys(r); __real_SDL_RenderPresent(r); assert(++steps<150); return;
    }
    __real_SDL_RenderPresent(r);
    if (quit_sent) {released(); return;}
    if (mode==0) transitions();
    if (mode==1) name_grid();
    if (mode==2) stage();
    if (mode==3) world_editor();
    if (mode==4) trigger_test();
    if (mode==6) guide_map_actions();
    if (mode==7) native_map_keys();
    assert(++steps<275);
}
