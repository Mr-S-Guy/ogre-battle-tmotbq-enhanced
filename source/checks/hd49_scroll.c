// Run via hd49_scroll.sh. The tests use the real frontend event loop on
// SDL dummy devices. No hardware-specific behavior is asserted here.
#define SDL_MAIN_HANDLED
#include <assert.h>
#include <math.h>
#include "platform/frontend.c"

static SDL_Window *window;
static int frames,steps;
static SDL_Event scroll_event(float y,int raw_y,int flipped) {
    SDL_Event e={.type=SDL_MOUSEWHEEL};
    e.wheel.y=raw_y;
    e.wheel.preciseY=y;
    e.wheel.direction=flipped?SDL_MOUSEWHEEL_FLIPPED:SDL_MOUSEWHEEL_NORMAL;
    return e;
}
static void post(SDL_Event e) {assert(SDL_PushEvent(&e)==1);}
static void quarter(PauseMenu *m,int n) {
    SDL_Event e=scroll_event(-.25f,0,0);
    for(int k=0;k<n;k++)pm_event(m,&e,1);
}
static void check_input(void) {
    ScrollInput st={0};
    SDL_Event e=scroll_event(.1f,0,0);
    int count=0;
    for(int i=1;i<=1000;i++) {
        e.wheel.y=!(i%10);
        count+=scroll_ticks(&st,&e.wheel,0);
        assert(count==i/10);
    }
    e=scroll_event(0,-2,1);
    assert(scroll_ticks(&st,&e.wheel,0)==(DESKTOP_MAC?-2:2));
    e=scroll_event(.5f,0,1);
    assert(scroll_ticks(&st,&e.wheel,0)==0);
    assert(scroll_ticks(&st,&e.wheel,0)==(DESKTOP_MAC?1:-1));
    e=scroll_event(.5f,0,0);
    assert(!scroll_ticks(&st,&e.wheel,1));
    assert(!scroll_ticks(&st,&e.wheel,2));
    e.wheel.which++;
    assert(!scroll_ticks(&st,&e.wheel,2));
    e.wheel.timestamp=UINT32_MAX-11;
    assert(!scroll_ticks(&st,&e.wheel,2));
    e.wheel.timestamp=29;
    assert(scroll_ticks(&st,&e.wheel,2)==1);
    assert(!scroll_ticks(&st,&e.wheel,2));
    e.wheel.timestamp+=400;
    assert(!scroll_ticks(&st,&e.wheel,2));
    e=scroll_event(-1,-1,0);
    assert(scroll_ticks(&st,&e.wheel,2)==-1);
    MapPointer p={.controller=1};
    MenuPointer c={.pad=1};
    e.wheel.preciseX=2.0f;
    assert(!mouse_activity(&p,&c,window,&e) && p.controller && c.pad);
    e.wheel.preciseX=0;
    assert(mouse_activity(&p,&c,window,&e) && !p.controller && !c.pad);
    e.wheel.preciseY=NAN;assert(!scroll_vertical(&e.wheel));
    e.wheel.preciseY=INFINITY;assert(!scroll_vertical(&e.wheel));
    e=scroll_event(0,INT32_MIN,1);assert(!scroll_vertical(&e.wheel));

    PauseMenu m={.open=1,.values={50,50,1,1}};
    pm_page(&m,PM_SOUNDS);
    quarter(&m,3);assert(m.values[0]==50);
    m.row=1;
    quarter(&m,1);assert(m.values[1]==50);
    quarter(&m,3);assert(m.values[1]==45 && m.values[0]==50);
    e=scroll_event(0,-1,0);
    pm_event(&m,&e,1);assert(m.values[1]==40);
    pm_page(&m,PM_HOME);quarter(&m,3);assert(!m.row);
    quarter(&m,1);assert(m.row==1);
    pm_page(&m,PM_CONTROLS);quarter(&m,4);assert(m.pos==1);
    pm_page(&m,PM_REP);quarter(&m,4);assert(m.scroll==2*BOOK_STEP);
    m.page=PM_CLASSES;m.book_top=51;m.book_index=52;
    quarter(&m,4);assert(m.book_top==52 && m.book_index==52);
    e=scroll_event(1,1,1);
    pm_event(&m,&e,1);assert(m.book_top==(DESKTOP_MAC?51:53) && m.book_index==52);
    puts("PASS fractions, integer fallback, direction, controller retention, malformed events, menu tabs, sliders, class selection and scrolling.");
}
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window*,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int i,Uint32 f) {
    (void)f;window=w;return __real_SDL_CreateRenderer(w,i,SDL_RENDERER_SOFTWARE);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void){return window;}
SDL_Window *__wrap_SDL_GetMouseFocus(void){return window;}
void __wrap_ui_mouse_wheel(int n){steps+=n;}
void __real_SDL_RenderPresent(SDL_Renderer *);
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    __real_SDL_RenderPresent(r);
    if(++frames==1) {
        check_input();
        SDL_Event e={.type=SDL_WINDOWEVENT};
        post(scroll_event(.75f,0,0));
        e.window.event=SDL_WINDOWEVENT_FOCUS_LOST;post(e);
        post(scroll_event(1,1,0));
        e.window.event=SDL_WINDOWEVENT_FOCUS_GAINED;post(e);
        post(scroll_event(.25f,0,0));
    } else if(frames==2) {
        assert(!steps);
        post(scroll_event(.75f,1,0));
        SDL_Event e=scroll_event(0,0,0);e.wheel.x=1;post(e);
    } else if(frames==3) {
        assert(steps==1);
        post(scroll_event(0,-3,0));
    } else if(frames==4) {
        assert(steps==-2);
        printf("PASS SDL wheel delivery across same-poll focus loss and return. Desktop profile %d.\n",HD_TEST_DESKTOP);
        post((SDL_Event){.type=SDL_QUIT});
    }
}
