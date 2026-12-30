// Real frontend input and persistent settings. All directories are disposable.
// Uses virtual controller profiles, a software display and simulated focus.
// The separate audio and native Options checks exercise other aspects.
#define __wrap_SDL_RenderPresent legacy_present
#define __wrap_run_frame legacy_frame
#include "hd17.c"
#undef __wrap_run_frame
#undef __wrap_SDL_RenderPresent
#include "platform/platform.h"
#include "platform/paths.h"
#include "platform/savestate.h"
#include "game/name_session.h"
#include "platform/pause_menu.h"
#include <errno.h>

static int issues,panx,pany,hot_saves,rate,bgm,fx,simulate_fail;
static void verify(int ok,const char *name) {
    if (!ok) { ++issues; fprintf(stderr,"FAIL %s, step %d, %s\n",profiles[device].name,steps,name); }
}
static void setfocus(int on) {
    SDL_Event e={.type=SDL_WINDOWEVENT};
    e.window.event=on?SDL_WINDOWEVENT_FOCUS_GAINED:SDL_WINDOWEVENT_FOCUS_LOST;
    focused=on;
    assert(SDL_PushEvent(&e)>0);
}
static void event(Uint32 kind) {
    SDL_Event e={.type=kind};
    assert(SDL_PushEvent(&e)>0);
}
static void release(SDL_Keycode k) {
    SDL_Event e={.type=SDL_KEYUP};
    e.key.keysym.sym=k;
    assert(SDL_PushEvent(&e)>0);
}
void __wrap_run_frame(void) {
    panx=ui_pan_x;pany=ui_pan_y;
    legacy_frame();
}
int __real_history_save(void);
int __wrap_history_save(void) {hot_saves++;return __real_history_save();}
void __real_apu_playback(int,int,int);
void __wrap_apu_playback(int r,int m,int e) {
    rate=r;bgm=m;fx=e;
    __real_apu_playback(r,m,e);
}
SDL_AudioDeviceID __wrap_SDL_OpenAudioDevice(const char *n,int cap,const SDL_AudioSpec *w,SDL_AudioSpec *h,int flags) {
    return 0;
}
int __real_rename(const char*,const char*);
int __wrap_rename(const char *a,const char *b) {
    if(simulate_fail){simulate_fail=0;errno=EACCES;return -1;}
    return __real_rename(a,b);
}
static void stick_focus(void) {
    // Do not allow an unfocused stick to move the cursor, pan the map,
    // or turn a fresh shoulder press into a save on focus return.
    static int before;
    switch(steps) {
    case 2:setfocus(0);AXIS(LEFTX,28000);AXIS(LEFTY,-25100);
        AXIS(RIGHTX,23800);AXIS(RIGHTY,22000);break;
    case 3:assert(!g_joy[0] && !panx && !pany);setfocus(1);break;
    case 4:verify(!g_joy[0],"left stick held through focus change moved the game cursor");
        verify(!panx && !pany,"right stick held through focus change moved the camera");
        AXIS(LEFTX,0);AXIS(LEFTY,0);AXIS(RIGHTX,0);AXIS(RIGHTY,0);break;
    case 5:assert(!g_joy[0] && !panx && !pany);
        AXIS(LEFTX,26000);AXIS(LEFTY,-25000);
        AXIS(RIGHTX,25000);AXIS(RIGHTY,21000);break;
    case 6:verify(g_joy[0]==0x900 && panx>0 && pany>0,"fresh sticks did not engage");
        AXIS(LEFTX,0);AXIS(LEFTY,0);AXIS(RIGHTX,0);AXIS(RIGHTY,0);
        setfocus(0);LT(1);break;
    case 7:before=frames;setfocus(1);break;
    case 8:verify(frames==before+1,"trigger held through focus change opened the guide");
        BUTTON(RIGHTSHOULDER,1);break;
    case 9:verify(!hot_saves,"unfocused trigger converted a fresh shoulder press to a save");
        verify(g_joy[0]==0x10,"right shoulder lost its normal action");
        BUTTON(RIGHTSHOULDER,0);LT(0);break;
    case 10:before=frames;LT(1);break;
    case 11:assert(frames==before);BUTTON(RIGHTSHOULDER,1);break;
    case 12:verify(hot_saves==1,"fresh modifier shortcut should save once");
        BUTTON(RIGHTSHOULDER,0);LT(0);break;
    case 13:assert(frames==before+1);
        if(!issues)printf("PASS %s background sticks, held left trigger and fresh inputs.\n",profiles[device].name);
        finish();break;
    }
}
static void set_motion(int x,int y) {
    SDL_Event e={.type=SDL_MOUSEMOTION};
    e.motion.x=x;e.motion.y=y;e.motion.xrel=1;
    assert(SDL_PushEvent(&e)==1);
}
static void downwheel(void) {
    SDL_Event e={.type=SDL_MOUSEWHEEL};
    e.wheel.y=-1;
    assert(SDL_PushEvent(&e)==1);
}
static void slider_wheel(void) {
    static int phase;
    switch(steps) {
    case 1:assert(bgm==100 && fx==100);phase=frames;
        key(SDLK_ESCAPE);key(SDLK_RETURN);break;
    case 2:assert(frames==phase);set_motion(ui_margin+116,145);downwheel();break;
    case 3:assert(frames==phase);key(SDLK_ESCAPE);key(SDLK_ESCAPE);break;
    case 4:verify(fx==95 && bgm==100,"wheel over sound effects changed the wrong channel");
        key(SDLK_ESCAPE);key(SDLK_RETURN);key(SDLK_DOWN);break;
    case 5:set_motion(ui_margin+116,94);downwheel();downwheel();break;
    case 6:key(SDLK_ESCAPE);key(SDLK_ESCAPE);break;
    case 7:verify(fx==95 && bgm==90,"wheel over Music changed the wrong channel");
        if(!issues)puts("PASS Both volume sliders respond to a wheel over the bar without changing the other slider.");
        finish();break;
    }
}
static void switching(void) {
    static int before;
    if(steps<2)return;
    int round=(steps-2)/18;
    int phase=(steps-2)%18;
    if(round==6) {
        if(!issues)printf("PASS %s guide overlap, mouse return, F6, F8, F11, resize, two reset types and retained pause, six cycles.\n",profiles[device].name);
        finish();return;
    }
    switch(phase) {
    case 0:assert(ui_margin>0 && !fs);before=frames;key(SDLK_SPACE);break;
    case 1:assert(before==frames);LT(1);break;
    case 2:assert(before==frames);release(SDLK_SPACE);break;
    case 3:assert(before==frames);BUTTON(Y,1);break;
    case 4:assert(before==frames && !ui_margin);BUTTON(Y,0);BUTTON(START,1);break;
    case 5:assert(before==frames && !ui_margin && fs);BUTTON(START,0);
        event(SDL_RENDER_TARGETS_RESET);key(SDLK_F8);break;
    case 6:assert(before==frames && ui_margin>0 && fs);
        event(SDL_RENDER_DEVICE_RESET);key(SDLK_F11);break;
    case 7:assert(before==frames && !fs);LT(0);break;
    case 8:assert(before+1==frames && !g_joy[0]);set_motion(167,62);key(SDLK_F6);break;
    case 9:assert(!SDL_GetWindowMouseRect(window));key(SDLK_F6);
        key(SDLK_p);before=frames;break;
    case 10:assert(before==frames && SDL_GetWindowMouseRect(window));
        LT(1);break;
    case 11:assert(before==frames);LT(0);break;
    case 12:assert(before==frames);key(SDLK_ESCAPE);key(SDLK_F8);break;
    case 13:assert(before==frames && !ui_margin);key(SDLK_F8);key(SDLK_ESCAPE);break;
    case 14:assert(before==frames && ui_margin>0);
        SDL_SetWindowSize(window,512,448);break;
    case 15:assert(before==frames && !ui_margin);
        SDL_SetWindowSize(window,640,360);break;
    case 16:assert(before==frames && ui_margin>0);key(SDLK_p);break;
    case 17:assert(before+1==frames);break;
    }
}
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    __real_SDL_RenderPresent(r);
    if(quit_sent){assert(!issues);return;}
    assert(steps<140);
    if(mode==30)stick_focus();
    else if(mode==31)slider_wheel();
    else if(mode==32)switching();
    else abort();
    steps++;
}
static void disk_roundtrip(void) {
    // Every volume pair, all map/combat and display/lock combinations.
    PauseMenu m={.open=1},old={0};
    uint8_t original[5];
    memcpy(original,g_wram+0x1659,sizeof original);
    int writes=0,retries=0;
    unsigned seen[16][16]={{0}};
    for(int a=0;a<=100;a++) for(int b=0;b<=100;b++){
        int i=101*a+b,screen=(i>>4)&15;
        pm_page(&m,PM_SOUNDS);pm_set(&m,0,a);pm_set(&m,1,b);
        pm_page(&m,PM_SPEED);pm_go(&m,PM_VALUE+(i%4));pm_go(&m,PM_VALUE+4+((i/4)%4));
        m.fullscreen=!!(screen&1);
        m.widescreen=!!(screen&2);
        m.mouse_lock=!!(screen&4);
        m.maximized=!!(screen&8);
        m.window_w=256+i%3000;m.window_h=224+i%1700;
        m.changed=1;
        if(i && i%317==0){
            simulate_fail=1;pm_store(&m);assert(m.changed && !simulate_fail);
            PauseMenu kept={0};pm_init(&kept);
            assert(!memcmp(kept.values,old.values,sizeof old.values));
            assert(kept.window_w==old.window_w && kept.window_h==old.window_h);
            retries++;
        }
        pm_store(&m);
        assert(!m.changed);
        PauseMenu n={0};
        pm_init(&n);
        assert(n.values[0]==a && n.values[1]==b);
        assert(n.values[2]==(i%4)+1 && n.values[3]==((i/4)%4)+1);
        assert(n.fullscreen==m.fullscreen && n.widescreen==m.widescreen &&
               n.mouse_lock==m.mouse_lock && n.maximized==m.maximized &&
               n.window_w==m.window_w && n.window_h==m.window_h);
        assert(!memcmp(original,g_wram+0x1659,sizeof original));
        seen[i%16][screen]++;
        old=n;writes++;
    }
    for(int j=0;j<16;j++)for(int k=0;k<16;k++)assert(seen[j][k]>0);
    printf("PASS %d saved and reread volume pairs covering all 256 combinations of two rates and four display/lock switches. %d failed settings replacements preserved the previous file and succeeded on retry.\n",writes,retries);
}
int __wrap_headless_run(const Options *o) {
    assert(o->no_sram && o->no_mods);
    disk_roundtrip();
    return 0;
}
