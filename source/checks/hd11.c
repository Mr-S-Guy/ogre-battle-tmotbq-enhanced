// Exercise Edit Units through the actual frontend with simulated desktop sizes.
// The two throwaway checkpoints are created by hd11.sh.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui/ui.h"
#include "game/wram.h"
#include "core/wide.h"
extern const char *ui_owner;
static SDL_Window *window;
static int frames, step, started, stage;
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window *,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int n,Uint32 f) {
    window=w;
    stage=!!getenv("HD16_STAGE");
    SDL_SetWindowSize(w,768,672);
    return __real_SDL_CreateRenderer(w,n,SDL_RENDERER_SOFTWARE);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void){return window;}
SDL_Window *__wrap_SDL_GetMouseFocus(void){return window;}
int __wrap_SDL_SetWindowFullscreen(SDL_Window *w,Uint32 f){
    SDL_SetWindowSize(w,f?1280:768,f?720:672);
    return 0;
}
static void check(SDL_Renderer *r, int editor, int m){
    assert(SDL_ShowCursor(SDL_QUERY)==SDL_DISABLE && SDL_GetWindowMouseRect(window));
    int w,h;
    SDL_RenderGetLogicalSize(r,&w,&h);
    if (ui_editor_active!=editor || ui_margin!=m || w!=256+2*m || h!=224){
        fprintf(stderr,"Unexpected width at step %d f=%d editor=%d size=%dx%d owner=%s\n",
            step,frames,ui_editor_active,w,h,ui_owner);
        abort();
    }
}
static void key(SDL_Keycode k){
    SDL_Event e={.type=SDL_KEYDOWN};
    e.key.keysym.sym=k;
    assert(SDL_PushEvent(&e)>0);
}
static void point(int x,int y,int b){
    SDL_Event m={.type=SDL_MOUSEMOTION};
    m.motion.x=x+ui_margin; m.motion.y=y;
    assert(SDL_PushEvent(&m)>0);
    if(b){
        SDL_Event e={.type=SDL_MOUSEBUTTONDOWN};
        e.button.button=b==2?SDL_BUTTON_RIGHT:SDL_BUTTON_LEFT;
        e.button.x=x+ui_margin; e.button.y=y;
        assert(SDL_PushEvent(&e)>0);
    }
}
void __real_run_frame(void);
void __wrap_run_frame(void){
    __real_run_frame();
    // Inspect every simulated frame including those skipped by the renderer.
    if (!stage && !getenv("HD16_WORLD") && (step==12 || step==13 || (step>=15 && step<=20))) {
        int x=step<=13?0:80;
        assert(ram16(0x7c)==x && ram16(0x7e)==0 && ram8(0x340)==x/8);
        assert(ram8(RAM_PANEL_BASE)==(x?3:0));
    }
    if(++frames>1700){fprintf(stderr,"Timed out at %d\n",step);abort();}
}
static void on_map(SDL_Renderer *r,int age){
    switch(step){
    case 0: if(age<8)return;
        key(SDLK_F11);break;
    case 1: if(age<8)return;
        check(r,0,71); assert(ui_map_active() && ui_native_pointer && !ui_menu_sword()); key(SDLK_F8);break;
    case 2: if(age<8)return;
        check(r,0,0); point(128,100,2);break;
    case 3: if(age<72)return;
        check(r,0,0); point(119,118,1);break;
    case 4: if(age<180)return;
        check(r,1,0); assert(ram16(RAM_WIDGET_END)==8 && !ui_map_active());
        key(SDLK_F8);break;
    case 5: if(age<8)return;
        check(r,1,71);point(119,117,1);break;
    case 6: if(age<84)return;
        check(r,1,71);assert(!strcmp(ui_owner,"unit picker") && ui_menu_sword());
        assert(!ui_editor_hit(299,61)); // formation excludes the stock
        point(120,120,1);break;
    case 7: if(age<118)return;
        check(r,1,71);assert(!strcmp(ui_owner,"widget menu"));
        assert(ram16(RAM_WIDGET_END)==5 && !ui_editor_hit(299,61));
        point(128,100,2);break;
    case 8: if(age<126)return;
        // Formation goes straight back to the command bar on cancel.
        check(r,1,71);assert(!strcmp(ui_owner,"widget menu") && ram16(RAM_WIDGET_END)==8);
        point(128,100,2);break;
    case 9: if(age<180)return;
        check(r,0,71); assert(wide_rows && !ui_editor_hit(299,61));
        printf("PASS battlefield F8 off -> editor original -> F8 on -> Formation -> battlefield wide.\n");
        key(SDLK_ESCAPE);break;
    default: return;
    }
    ++step; started=frames;
}
static void from_world(SDL_Renderer *r,int age){
    switch(step){
    case 0: if(age<8)return;
        key(SDLK_F11);break;
    case 1: if(age<45)return;
        check(r,0,71);assert(ui_world_active && ui_menu_sword());point(109,105,1);break;
    case 2: if(age<185)return;
        check(r,1,71);assert(!ui_map_active() && !ui_editor_hit(288,53));
        // The previous world-menu click (109,105) is above the Edit Units icons.
        assert(ui_native_pointer && ui_menu_sword());
        key(SDLK_F8);break;
    case 3: if(age<10)return;
        check(r,1,0);key(SDLK_F11);break;
    case 4: if(age<10)return;
        check(r,1,0);key(SDLK_F11);break;
    case 5: if(age<10)return;
        check(r,1,0);key(SDLK_F8);break;
    case 6: if(age<10)return;
        check(r,1,71);SDL_SetWindowSize(window,960,600);break;
    case 7: if(age<10)return;
        check(r,1,51);SDL_SetWindowSize(window,1280,720);break;
    case 8: if(age<10)return;
        check(r,1,71);
        printf("PASS world menu wide, 398/256 F8, F11 round trip, 358 at 16:10, 398 at 16:9.\n");
        point(71,117,1);break;
    case 9: if(age<75)return;
        check(r,1,71);assert(!strcmp(ui_owner,"unit picker") && ui_menu_sword());
        assert(ui_editor_hit(287,52) && !ui_editor_hit(-26,45) && !ui_editor_hit(287,187));
        point(287,52,0);break;
    case 10: if(age<18)return;
        assert(!ram8(RAM_PANEL_BASE));point(287,187,1);break;
    case 11: if(age<20)return;
        assert(!ram8(RAM_PANEL_BASE));point(287,52,1);break;
    case 12: if(age<90)return;
        check(r,1,71);assert(!ram8(RAM_PANEL_BASE) && !strcmp(ui_owner,"widget menu"));
        assert(ram16(RAM_WIDGET_END)==8 && !ui_editor_hit(-27,116));
        point(128,100,2);break;
    case 13: if(age<94)return;
        check(r,1,71);assert(!ui_editor_hit(-27,116) && ui_editor_hit(287,52));
        printf("PASS right stock, eight characters, return to the same columns with no pan.\n");
        { SDL_Event e={.type=SDL_MOUSEWHEEL};e.wheel.y=-1;assert(SDL_PushEvent(&e)>0); }
        break;
    case 14: if(age<90)return;
        check(r,1,71);assert(ui_editor_hit(-27,116) && !ui_editor_hit(287,52));
        assert(ram8(RAM_PANEL_BASE)==3 && ram16(0x7c)==80);
        point(-27,116,1);break;
    case 15: if(age<95)return;
        check(r,1,71);assert(ram8(RAM_PANEL_BASE)==3 && !strcmp(ui_owner,"widget menu"));
        assert(ram16(RAM_WIDGET_END)==5 && ram8(0x346)==1);
        point(128,100,2);break;
    case 16: if(age<95)return;
        check(r,1,71);assert(ui_editor_hit(-27,116) && !ui_editor_hit(287,52));
        printf("PASS wheel moved one column, left middle click opened unit 2, Back preserved the view.\n");
        point(-27,180,1);break;
    case 17: if(age<10)return;
        key(SDLK_F8);break;
    case 18: if(age<100)return;
        check(r,1,0);assert(!strcmp(ui_owner,"widget menu") && ram8(0x346)==2);
        key(SDLK_F8);break;
    case 19: if(age<10)return;
        check(r,1,71);point(128,100,2);break;
    case 20: if(age<95)return;
        check(r,1,71);assert(ui_editor_hit(-27,116));
        printf("PASS bottom left selected unit 3 through F8 off/on and Back. No offset changes.\n");
        key(SDLK_ESCAPE);break;
    default: return;
    }
    ++step; started=frames;
}
// Run from an isolated world state with HD font. Add a western test
// marker to exercise both ends before launching the original stage.
static void parchment(SDL_Renderer *r,int age) {
    if(step<=16 && step>0 && age>=8) assert(ui_world_active);
    switch(step) {
    case 0: if(age<10)return;
        check(r,0,0);assert(ui_world_active);
        key(SDLK_F11);break;
    case 1: if(age<12)return;
        check(r,0,71);assert(ram8(0xcb)==2);
        key(SDLK_F8);break;
    case 2: if(age<10)return;
        check(r,0,0);point(128,100,2);break;
    case 3: if(age<60)return;
        check(r,0,0);assert(ram8(0xcb)==1);
        key(SDLK_F8);break;
    case 4: if(age<12)return;
        check(r,0,71);point(240,104,0);break;
    case 5: if(age<12)return;
        assert(ram8(0x412)==11);
        point(4,56,1);break;
    case 6: if(age<12)return;
        assert(ram8(0x412)==0 && ram8(0xcb)==1);
        ram8_set(0x410+27,6);point(5,56,0);break;
    case 7: if(age<12)return;
        assert(ram8(0x412)==35 && ram8(0x441)+(int16_t)ram16(0x80)==7);
        key(SDLK_F8);break;
    case 8: if(age<10)return;
        check(r,0,0);assert(ram8(0x412)==35);
        key(SDLK_F8);break;
    case 9: if(age<10)return;
        check(r,0,71);assert(ram8(0x412)==35);
        printf("PASS original width, world menu at 398, F8 both ways, east and west hover, locked stage ignored.\n");
        key(SDLK_F11);break;
    case 10: if(age<15)return;
        check(r,0,0);SDL_SetWindowSize(window,1280,800);break;
    case 11: if(age<15)return;
        check(r,0,51);point(240,104,0);break;
    case 12: if(age<14)return;
        check(r,0,51);assert(ram8(0x412)==11);
        SDL_SetWindowSize(window,1280,720);break;
    case 13: if(age<15)return;
        check(r,0,71);point(295,99,2);break;
    case 14: if(age<60)return;
        assert(ram8(0xcb)==2);check(r,0,71);point(128,102,1);break;
    case 15: if(age<88)return;
        check(r,0,71);assert(!strcmp(ui_owner,"options") && ui_menu_sword());point(128,100,2);break;
    case 16: if(age<95)return;
        check(r,0,71);assert(ram8(0xcb)==2);
        printf("PASS window, 16:10, 16:9, right-click on wood, Options and Back.\n");
        point(126,102,2);break;
    case 17: if(age<60)return;
        assert(ram8(0xcb)==1);ram8_set(0x410+27,0);
        point(240,104,1);break;
    case 18: if(age<160)return;
        check(r,0,71);assert(!ui_world_active && ram8(0x15fc)==0);break;
    case 19: if(age<910)return;
        check(r,0,71);assert(!ui_world_active && wide_rows && ui_map_active());
        printf("PASS Castle of Warren selected at x=240. Stage card centered, battlefield wide.\n");
        key(SDLK_ESCAPE);break;
    default: return;
    }
    ++step; started=frames;
}

void __real_SDL_RenderPresent(SDL_Renderer *);
void __wrap_SDL_RenderPresent(SDL_Renderer *r){
    __real_SDL_RenderPresent(r);
    if (getenv("HD16_WORLD")) parchment(r,frames-started);
    else if (stage) on_map(r,frames-started);
    else from_world(r,frames-started);
}
