// Optional full SDL input check. The companion script creates a throwaway
// world map checkpoint. Only window size, focus and desktop fullscreen
// are simulated. The game handles SDL events and computes the route.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "ui/ui.h"
#include "game/wram.h"
#include "core/wide.h"
extern const char *ui_owner;
static int step, age, frames, side, cam_x, cam_y, dx, dy, drift, start, unit_x;
static SDL_Window *window;
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window *,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int i,Uint32 f) {
    side=atoi(getenv("SIDE"));
    window=w;
    SDL_SetWindowSize(w,768,672);
    return __real_SDL_CreateRenderer(w,i,SDL_RENDERER_SOFTWARE);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void) {return window;}
SDL_Window *__wrap_SDL_GetMouseFocus(void) {return window;}
int __wrap_SDL_SetWindowFullscreen(SDL_Window *w,Uint32 flags){
    SDL_SetWindowSize(w,flags?2560:768,flags?1440:672);
    return 0;
}
static void expect_view(SDL_Renderer *r, int margin) {
    int w=0,h=0;
    SDL_RenderGetLogicalSize(r,&w,&h);
    assert(ui_margin==margin && w==256+2*margin && h==224);
}
static void key(SDL_Keycode k) {
    SDL_Event e={.type=SDL_KEYDOWN};e.key.keysym.sym=k;
    assert(SDL_PushEvent(&e)>0);
}
static void resize(int w,int h,Uint8 event) {
    SDL_SetWindowSize(window,w,h);
    SDL_Event e={.type=SDL_WINDOWEVENT};
    e.window.event=event;
    assert(SDL_PushEvent(&e)>0);
}
static void point(int x,int y,int click) {
    SDL_Event m={.type=SDL_MOUSEMOTION};
    m.motion.x=x+ui_margin;m.motion.y=y;
    assert(SDL_PushEvent(&m)>0);
    if(click) {
        SDL_Event e={.type=SDL_MOUSEBUTTONDOWN};
        e.button.button=click==2?SDL_BUTTON_RIGHT:SDL_BUTTON_LEFT;e.button.x=x+ui_margin;e.button.y=y;
        assert(SDL_PushEvent(&e)>0);
    }
}
void __real_run_frame(void);
void __wrap_run_frame(void) {
    __real_run_frame();
    frames++;
    if(step>=3 && step<=9 && (ram16(0x7c)!=cam_x || ram16(0x7e)!=cam_y)) drift++;
    if(frames>2700)abort();
}
void __real_SDL_RenderPresent(SDL_Renderer*);
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    __real_SDL_RenderPresent(r);
    assert(window);
    int ux=(int16_t)ram16(0x14ed),uy=(int16_t)ram16(0x1517);
    int edge=side<0?-71:326;
    if(age++==0)fprintf(stderr,"f=%d step=%d owner=%s width=%d unit=%d,%d camera=%d,%d drift=%d\n",frames,step,ui_owner,ui_margin*2+256,ux,uy,ram16(0x7c),ram16(0x7e),drift);
    switch(step) {
    case 0: if(frames<6)return;
        if (side<0) key(SDLK_F11);
        else resize(2560,1440,SDL_WINDOWEVENT_MAXIMIZED);
        step=30;age=0;return;
    case 30: expect_view(r,71);if(age<10)return;
        point(128,100,2);break;
    case 31: expect_view(r,71);if(age<200)return;
        point(240,104,1);break;
    case 32: {
        static int shown, panned, passed;
        if (!wide_rows) {
            assert(!shown);
            expect_view(r,71); // world map and chapter card
            return;
        }
        expect_view(r,71);
        if (!ui_map_active()) {
            assert(SDL_GetWindowMouseRect(window) && SDL_ShowCursor(SDL_QUERY)==SDL_DISABLE);
            if (!shown) {
                assert(wide_stage_hud);
                cam_x=ram16(0x7c);cam_y=ram16(0x7e);
                fprintf(stderr,"First battlefield frame at %d, camera=%d,%d, width=398.\n",frames,cam_x,cam_y);
            }
            shown++;
            if(shown==110)key(SDLK_F12);
            if(cam_x!=ram16(0x7c) || cam_y!=ram16(0x7e))panned++;
            return;
        }
        if (!passed) {
            assert(shown>200 && panned>50);
            fprintf(stderr,"PASS %s, %d opening presentations including boss and pan, all wide before input.\n",
                    side<0?"fullscreen":"maximized window",shown);
            passed=1;
        }
        if (age<980)return;
        step=1;age=0;return;
    }
    case 1: if(ui_margin!=71||age<3)return;key(SDLK_F12);point(side<0?326:-71,110,0);break;
    case 2: if(side<0?ux> -30:ux<272)return;
        point(128,110,0);step=20;age=0;return;
    case 20: if(age<18)return;
        cam_x=ram16(0x7c);cam_y=ram16(0x7e);unit_x=ux;start=frames;
        assert(!!SDL_GetWindowMouseRect(window));
        point(ux+8,uy+8,1);
        step=3;age=0;return;
    case 3: if(strcmp(ui_owner,"widget menu")||age<22)return;
        assert(SDL_GetWindowMouseRect(window) && !ui_map_active());
        if(ram16(RAM_WIDGET_END)==2)point(120,122,1);break;
    case 4: if(strcmp(ui_owner,"widget menu")||ram16(RAM_WIDGET_END)<8||age<22)return;
        key(SDLK_F12);
        expect_view(r,71);
        if(side<0)key(SDLK_F11);
        else resize(768,672,SDL_WINDOWEVENT_RESTORED);
        step=21;age=0;return;
    case 21: if(age<6)return;
        expect_view(r,0);key(SDLK_F11);break;
    case 22: if(age<6)return;
        expect_view(r,71);assert(!strcmp(ui_owner,"widget menu"));
        fprintf(stderr,"PASS fullscreen restored inside the unit window.\n");
        point(111,119,1);step=5;age=0;return;
    case 5: if(strcmp(ui_owner,"map: terrain info box")||age<38)return;
        assert(SDL_GetWindowMouseRect(window) && ui_dialog_active() && !ui_map_active());
        point(105,60,1);break;
    case 6: if(strncmp(ui_owner,"message window:",15)||age<40)return;
        assert(SDL_GetWindowMouseRect(window) && ui_dialog_active() && !ui_map_active());
        fprintf(stderr,"PASS mouse remains confined in unit menu, terrain box and tutorial message.\n");
        point(105,60,1);break;
    case 7: if(!ui_map_active()||ui_margin!=71||age<32)return;
        assert(ppu_m7_to_map(edge,105,&dx,&dy));point(edge,105,1);break;
    case 8: if(!ram8(0x19a6)||ram16(0x1905)==32767)return;
        fprintf(stderr,"order at (%d,105) expected %d,%d actual %d,%d route %d\n",edge,dx,dy,ram16(0x1905)/16,ram16(0x192d)/16,ram8(0x19a6));
        assert(ram16(0x1905)==dx*16 && ram16(0x192d)==dy*16);
        key(SDLK_F12);break;
    case 9: if(age<72)return;
        assert(!drift && ux!=unit_x);
        fprintf(stderr,"PASS SDL side %d with HD font, %d frames checked, %d camera changes.\n",side,frames-start,drift);
        point(ux+8,uy+8,1);break;
    case 10: if(strcmp(ui_owner,"widget menu") || age<48)return;
        point(111,119,1);break;
    case 11: if(age<36)return;
        assert(ram8(RAM_WIDGET_KIND+6)==1);
        point(135,119,1);break;
    case 12: if(!ui_destination_active() || ram8(RAM_MAP_BUSY) || age<60)return;
        assert(ram16(0x18d7)==dx*16 && ram16(0x1901)==dy*16);
        expect_view(r,71);
        key(SDLK_F11);break;
    case 13: if(age<6)return;
        expect_view(r,0);key(SDLK_F11);break;
    case 14: if(age<6)return;
        expect_view(r,71);assert(ui_destination_active());
        fprintf(stderr,"PASS fullscreen restored at the flag.\n");
        key(SDLK_F8);break;
    case 15: if(age<5)return;
        expect_view(r,0);key(SDLK_F11);break;
    case 16: if(age<5)return;
        expect_view(r,0);key(SDLK_F11);break;
    case 17: if(age<5)return;
        expect_view(r,0);key(SDLK_F8);break;
    case 18: if(age<6)return;
        expect_view(r,71);assert(ui_destination_active());
        fprintf(stderr,"PASS explicit F8 setting survived F11, F8 restored width.\n");
        cam_x=ram16(0x7c);cam_y=ram16(0x7e);
        point(edge,105,side<0?1:2);break;
    case 19: if(age<48)return;
        expect_view(r,71);
        assert(ui_map_active() && !ui_destination_active() && !ui_target_on);
        assert(ram16(0x1901)==32767 && ram16(0x1905)==dx*16 && ram16(0x192d)==dy*16);
        assert(cam_x==ram16(0x7c) && cam_y==ram16(0x7e));
        fprintf(stderr,"PASS %s-click dismissal, order intact, no edge drift.\n",side<0?"left":"right");
        point(side<0?-70:325,106,0);step=23;age=0;return;
    case 23: if(age<18)return;
        assert(cam_x!=ram16(0x7c));fprintf(stderr,"Edge scroll resumed after motion.\n");
        point(128,110,0);key(SDLK_F11);break;
    case 24: if(age<8)return;
        expect_view(r,0);key(SDLK_F11);break;
    case 25: if(age<8)return;
        expect_view(r,71);fprintf(stderr,"PASS fullscreen restored during ordinary play.\n");
        key(SDLK_F11);break;
    case 26: if(age<6)return;
        expect_view(r,0);key(SDLK_p);break;
    case 27: if(age<4)return;
        expect_view(r,0);resize(1920,1200,SDL_WINDOWEVENT_MAXIMIZED);break;
    case 28: if(age<4)return;
        expect_view(r,51);resize(2560,1440,SDL_WINDOWEVENT_RESIZED);break;
    case 29: if(age<4)return;
        expect_view(r,71);
        fprintf(stderr,"PASS paused window, 256 to 358 to 398 logical pixels.\n");
        key(SDLK_ESCAPE);step=99;return;
    default: return;
    }
    step++;age=0;
}
