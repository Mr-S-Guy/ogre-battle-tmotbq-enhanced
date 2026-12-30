// Test the live SDL path, including the actual renderer and input switching.
#define __wrap_SDL_RenderPresent previous_present
#include "hd17.c"
#undef __wrap_SDL_RenderPresent
#include "platform/display_hint.h"

static void hint_matches(SDL_Renderer *r,int type) {
    static uint32_t pixels[1592*896];
    static GuideCanvas expected;
    int width,height;
    assert(guide_opening);
    assert(!SDL_GetRendererOutputSize(r,&width,&height));
    assert(height==896 && width==(256+2*ui_margin)*4);
    assert(!SDL_RenderReadPixels(r,NULL,SDL_PIXELFORMAT_ARGB8888,pixels,4*width));
    hint_layout(&expected,type);
    int w=type<0?HINT_KEYS:HINT_PAD;
    static uint32_t check[4*HINT_H*HINT_PAD];
    gd_raster(&expected,w,HINT_H,check,2*w,2*w,2*HINT_H);
    for (int y=0;y<HINT_H*2;y++) for(int x=0;x<w*2;x++) {
        uint32_t want=check[y*2*w+x];
        if ((want>>24)!=255) continue;
        int pos=(16+y)*width+width-16-2*w+x;
        if ((pixels[pos]^want)&0xffffff) {
            fprintf(stderr,"Startup hint mismatch at step %d, type %d, %d,%d\n",steps,type,x,y);
            abort();
        }
    }
}

static void title_hint(SDL_Renderer *r) {
    int type=profiles[device].type;
    switch(steps) {
    case 1: hint_matches(r,-1); BUTTON(Y,1); break;
    case 3: hint_matches(r,type); BUTTON(Y,0); motion(102,0); break;
    case 5: hint_matches(r,type); key(SDLK_LSHIFT); break;
    case 7: hint_matches(r,-1); BUTTON(Y,1); break;
    case 9: hint_matches(r,type); BUTTON(Y,0); motion(105,3); break;
    case 11: hint_matches(r,-1); LT(1); break;
    case 14:
        hint_matches(r,type);
        guide_inspect_page(r,device,0,ui_title_choices);
        assert(guide_page(-1)==GUIDE_TITLE_NEW);
        LT(0); break;
    case 17: {
        hint_matches(r,type);
        SDL_Event e={.type=SDL_RENDER_DEVICE_RESET}; assert(SDL_PushEvent(&e)>0);
        break;
    }
    case 20: hint_matches(r,type); BUTTON(START,1); break;
    case 24: BUTTON(START,0); break;
    case 32:
        assert(!guide_opening && guide_page(-1)==GUIDE_WAIT);
        printf("PASS %s title hint, drift, keyboard, pad, mouse, trigger, reset and menu exit.\n",profiles[device].name);
        finish(); break;
    }
}

// The last active controller wins even when the others remain connected.
static void switch_pads(SDL_Renderer *r) {
    static SDL_Joystick *xbox, *ps;
    switch (steps) {
    case 1: hint_matches(r,-1); xbox=stick; BUTTON(Y,1); break;
    case 3: hint_matches(r,profiles[1].type); BUTTON(Y,0); attach(4); ps=stick; break;
    case 5: hint_matches(r,profiles[1].type); BUTTON(Y,1); break;
    case 7: hint_matches(r,profiles[4].type); BUTTON(Y,0); attach(5); break;
    case 9: hint_matches(r,profiles[4].type); BUTTON(Y,1); break;
    case 11: hint_matches(r,profiles[5].type); BUTTON(Y,0);
        assert(!SDL_JoystickSetVirtualButton(xbox,SDL_CONTROLLER_BUTTON_Y,1)); break;
    case 13: hint_matches(r,profiles[1].type);
        assert(!SDL_JoystickSetVirtualButton(xbox,SDL_CONTROLLER_BUTTON_Y,0));
        key(SDLK_LSHIFT); break;
    case 15: hint_matches(r,-1);
        assert(!SDL_JoystickSetVirtualAxis(ps,SDL_CONTROLLER_AXIS_LEFTY,24000)); break;
    case 17: hint_matches(r,profiles[4].type); motion(105,3); break;
    case 19: hint_matches(r,-1); BUTTON(Y,1); break;
    case 21: hint_matches(r,profiles[5].type); SDL_JoystickClose(stick);
        assert(!SDL_JoystickDetachVirtual(index_of_stick)); break;
    case 24: hint_matches(r,-1); SDL_JoystickClose(ps); SDL_JoystickClose(xbox);
        printf("PASS one main menu, three connected controllers, keyboard, mouse and unplug.\n");
        finish(); break;
    }
}

// Check both the frame counter and game state during a guide hold.
static unsigned char saved_wram[sizeof g_wram], saved_pixels[sizeof g_framebuf];
static int visible_frame;
static void snapshot(void) {
    visible_frame=frames;
    memcpy(saved_wram,g_wram,sizeof g_wram);
    memcpy(saved_pixels,g_framebuf,sizeof g_framebuf);
}
static void still(void) {
    assert(frames==visible_frame && !fast);
    assert(!memcmp(saved_wram,g_wram,sizeof g_wram));
    assert(!memcmp(saved_pixels,g_framebuf,sizeof g_framebuf));
}

// Freeze the preview twice, once during camera motion and again at the
// destination. Only advance the script when the game owns the camera.
static void view_path(SDL_Renderer *r,int back) {
    static int x,y,camera,settled,held,opened;
    int accept=profiles[device].south?0:1;
    int exit_button=back?1-accept:accept;
    int actual=guide_page(-1);
    if (steps==0) { x=ram16(0x1905); y=ram16(0x192d); assert(x!=32767); }
    if (steps==1) press(accept,1);
    if (steps==5) press(accept,0);
    if (held) {
        still();
        assert(actual==opened);
        guide_inspect_page(r,device,0,actual);
        if (!--held) LT(0);
    } else if (steps>=6 && steps<36 && ui_destination_active()) {
        int busy=ram8(RAM_MAP_BUSY)!=0;
        assert(actual==(busy?GUIDE_CAMERA:GUIDE_VIEW));
        if (busy ? !camera++ : !settled++) {
            snapshot();
            held=5; opened=actual;
            LT(1);
        }
    }
    if (steps==40) { assert(camera && settled && !held); press(exit_button,1); }
    if (steps==49) press(exit_button,0);
    if (steps==72) {
        assert(!ui_destination_active() && (actual&GUIDE_PAGE_MASK)==GUIDE_PLAY);
        assert(x==ram16(0x1905) && y==ram16(0x192d) && ram8(0x19a6));
        guide_inspect_page(r,-1,0,actual);
        printf("PASS view destination, frozen and resumed camera, return with %s and unchanged order.\n",back?"Back":"Confirm");
        finish();
    }
}

#include "game/names.h"
#include "game/name_session.h"
#include "platform/guide_key.h"

static void space_up(void) {
    SDL_Event e={.type=SDL_KEYUP}; e.key.keysym.sym=SDLK_SPACE;
    assert(SDL_PushEvent(&e)>0);
}
static void typed(const char *s) {
    SDL_Event e={.type=SDL_TEXTINPUT};
    SDL_strlcpy(e.text.text,s,sizeof e.text.text);
    assert(SDL_PushEvent(&e)>0);
}
static void key_names(SDL_Renderer *r,int rename) {
    int page=rename?GUIDE_RENAME:GUIDE_NEW_NAME;
    switch(steps) {
    case 3:
        if (rename) { assert(names_card(&(NameCard){0})); key(SDLK_F9); }
        break;
    case 12:
        assert(name_screen() && rename_active()==rename && !ram8(0x442));
        typed("A"); key(SDLK_SPACE); typed(" "); space_up(); typed("B");
        break;
    case 28:
        assert(ram8(0x442)==3 && ram8(0x85a)=='A' && ram8(0x85c)==' ' && ram8(0x85e)=='B');
        key(SDLK_SPACE); typed(" "); break;
    case 53:
        assert(guide_page(-1)==page);
        guide_inspect_page(r,7,0,page);
        key(SDLK_SPACE); typed(" "); typed("X"); key(SDLK_BACKSPACE); key(SDLK_RETURN);
        break;
    case 56:
        guide_inspect_page(r,7,0,page);
        assert(ram8(0x442)==3 && ram8(0x85e)=='B');
        space_up(); break;
    case 59:
        guide_inspect(r,-1,0);
        assert(ram8(0x442)==3);
        key(SDLK_SPACE); typed(" "); typed("C"); space_up();
        break;
    case 73:
        assert(ram8(0x442)==5 && ram8(0x860)==' ' && ram8(0x862)=='C');
        if (rename) key(SDLK_ESCAPE);
        break;
    case 78:
        if (rename) assert(!rename_active());
        printf("PASS %s name, tap, hold, repeat, release, typed spaces and letter ordering.\n",rename?"Rename":"New Game");
        finish();break;
    }
}
static void key_switch(SDL_Renderer *r) {
    if (steps>=2 && steps<=12) still();
    if (steps==15) assert(frames>visible_frame);
    switch(steps) {
    case 1: hint_matches(r,-1); snapshot(); key(SDLK_SPACE); break;
    case 3: hint_matches(r,-1); guide_inspect_page(r,7,0,GUIDE_TITLE_NEW); LT(1); break;
    case 6: hint_matches(r,profiles[device].type); guide_inspect_page(r,device,0,GUIDE_TITLE_NEW); LT(0); break;
    case 8: guide_inspect_page(r,7,0,GUIDE_TITLE_NEW); key(SDLK_LSHIFT); break;
    case 10: {
        hint_matches(r,-1);
        SDL_Event e={.type=SDL_RENDER_DEVICE_RESET};
        assert(SDL_PushEvent(&e)>0); break;
    }
    case 12: {
        guide_inspect_page(r,7,0,GUIDE_TITLE_NEW);
        SDL_Event e={.type=SDL_WINDOWEVENT};e.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
        assert(SDL_PushEvent(&e)>0);
        break;
    }
    case 15: guide_inspect(r,-1,0); space_up(); key(SDLK_SPACE); break;
    case 18: guide_inspect_page(r,7,0,GUIDE_TITLE_NEW); space_up(); break;
    case 22: guide_inspect(r,-1,0); BUTTON(START,1); break;
    case 25: BUTTON(START,0); break;
    case 34: assert(!guide_opening);
        printf("PASS Space and %s guide handoff, reset, lost focus, release and title exit.\n",profiles[device].name);
        finish();break;
    }
}
static void key_guard(SDL_Renderer *r) {
    if (steps>=2 && steps<=23) still();
    static int before;
    int page=guide_page(-1);
    switch(steps) {
    case 1: snapshot(); key(SDLK_SPACE); break;
    case 4: {
        assert((page&GUIDE_PAGE_MASK)==GUIDE_AMOUNT && guide_arg(page)==14);
        guide_inspect_page(r,7,0,page);
        before=ram8(RAM_NUMBER_VALUE);
        wheel(); key(SDLK_RETURN);
        SDL_Event e={.type=SDL_MOUSEBUTTONDOWN};
        e.button.x=ui_margin+66; e.button.y=176;e.button.button=SDL_BUTTON_LEFT;
        assert(SDL_PushEvent(&e)>0);
        e.button.button=SDL_BUTTON_RIGHT;assert(SDL_PushEvent(&e)>0);
        break;
    }
    case 8: key(SDLK_p); break;
    case 12: guide_inspect_page(r,7,0,page|GUIDE_PAUSED); key(SDLK_p); break;
    case 23: assert((page&GUIDE_PAGE_MASK)==GUIDE_AMOUNT && ram8(RAM_NUMBER_VALUE)==before);
        guide_inspect_page(r,7,0,page); space_up(); break;
    case 25: guide_inspect(r,-1,0); wheel(); break;
    case 46: assert((page&GUIDE_PAGE_MASK)==GUIDE_AMOUNT && ram8(RAM_NUMBER_VALUE)==before+1);
        printf("PASS Shop, Space blocks hidden clicks and wheel, pause and release, wheel increases digit.\n");
        finish();break;
    }
}

void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    const char *name=getenv("HD25_CASE");
    if (!quit_sent) {
        if (!strcmp(name,"name-space")) key_names(r,0);
        else if (!strcmp(name,"rename-space")) key_names(r,1);
        else if (!strcmp(name,"title-space")) key_switch(r);
        else if (!strcmp(name,"guard")) key_guard(r);
        else if (!strcmp(name,"title")) title_hint(r);
        else if (!strcmp(name,"switch-pads")) switch_pads(r);
        else if (!strcmp(name,"view-back") || !strcmp(name,"view-ok"))
            view_path(r,!strcmp(name,"view-back"));
        else if (!strcmp(name,"boot")) {
            if (steps==0 || steps==3) hint_matches(r,-1);
            if (steps==4) { printf("PASS keyboard startup hint on cold boot.\n"); finish(); }
        } else {
            int desktop=getenv("HD26_SPACE")!=NULL;
            // Wait for even the eight-frame destination poll on a restored
            // state. Once the guide opens that poll will also stop.
            if (steps==8) { snapshot(); if(desktop) key(SDLK_SPACE); else LT(1); }
            if (steps>=9 && steps<=15) still();
            int expected=atoi(getenv("HD25_PAGE"));
            if (steps==9 || steps==15) {
                int actual=guide_page(-1);
                if ((actual&GUIDE_PAGE_MASK)!=expected || guide_opening) {
                    fprintf(stderr,"FAIL %s step %d, guide %d expected %d, startup %d\n",
                            name,steps,actual,expected,guide_opening);
                    abort();
                }
                if(!strcmp(name,"shopamount") || !strcmp(name,"sellamount")) {
                    int sale=!strcmp(name,"sellamount");
                    assert(guide_arg(actual)==(sale?35:14));
                    assert(!strcmp(gd_actions(profiles[device].type,actual).heading,sale?"SHOP / SELL":"SHOP / BUY"));
                }
                guide_inspect_page(r,desktop?7:device,0,actual);
                if (steps==15) { if(desktop) space_up(); else LT(0); }
            }
            if (steps==18) {
                assert(frames>visible_frame);
                guide_inspect(r,-1,0);
                printf("PASS %s on %s with guide, frozen memory and frame, then resume.\n",name,desktop?"keyboard and mouse":profiles[device].name);
                finish();
            }
        }
        assert(++steps<=88);
    }
    __real_SDL_RenderPresent(r);
}
