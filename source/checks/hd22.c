// Native entry and card integration via the actual SDL frontend.
#define __wrap_SDL_RenderPresent old_present
#include "hd17.c"
#undef __wrap_SDL_RenderPresent
#include "game/names.h"
#include "game/name_session.h"
int __real_history_save(void);
int __wrap_history_save(void) { int ok=__real_history_save(); saves+=ok; return ok; }
static void type_text(const char *s) {
    SDL_Event e={.type=SDL_TEXTINPUT};
    SDL_strlcpy(e.text.text,s,sizeof e.text.text);
    assert(SDL_PushEvent(&e)>0);
}
static void point(int x,int y) {
    SDL_Event e={.type=SDL_MOUSEBUTTONDOWN};
    e.button.x=ui_margin+x; e.button.y=y; e.button.button=SDL_BUTTON_LEFT;
    assert(SDL_PushEvent(&e)>0);
}
static NameCard home;
static void expect_card(const char *s) {
    NameCard c;
    assert(!rename_active() && names_card(&c));
    assert(c.id==home.id && !strcmp(c.name,s));
    assert(c.x==home.x && c.y==home.y);
}
static void expect_input(const char *s) {
    assert(name_screen() && ram8(0x442)==strlen(s));
    for (int i=0;s[i];i++) assert(ram8(0x85a+2*i)==s[i]);
}
static void test_card(void) {
    int confirm=profiles[device].south ? SDL_CONTROLLER_BUTTON_A : SDL_CONTROLLER_BUTTON_B;
    int cancel=profiles[device].south ? SDL_CONTROLLER_BUTTON_B : SDL_CONTROLLER_BUTTON_A;
    switch(steps) {
    case 4:
        assert(names_card(&home) && !home.changed && home.id>0);
        assert(!names_allowed(0) && !names_allowed(100));
        point(home.x+4,home.y+4); break;
    case 11:
        assert(ram8(0x76)==0x62); // the native fairy's sprite bank
        assert(rename_active()); expect_input("");
        key(SDLK_p); type_text("pxqz!"); key(SDLK_BACKSPACE); type_text("1234");
        key(SDLK_F5); key(SDLK_F7); break;
    case 14:
        assert(ram8(0x440)==5 && ram8(0x4a0)==2 && ram8(0x441)==109);
        break;
    case 44: expect_input("PXQZ1234"); assert(!saves && loads<=1); key(SDLK_RETURN); break;
    case 60: expect_card("PXQZ1234"); key(SDLK_F5); break;
    case 64: assert(saves==1);
        if(home.up) BUTTON(DPAD_UP,1); else BUTTON(Y,1);
        break;
    case 68: BUTTON(DPAD_UP,0); BUTTON(Y,0); break;
    case 72: press(confirm,1); break;
    case 79: assert(rename_active()); expect_input(""); press(confirm,0); break;
    case 84: BUTTON(DPAD_RIGHT,1); break;
    case 87: BUTTON(DPAD_RIGHT,0); break;
    case 92: press(confirm,1); break;
    case 95: press(confirm,0); break;
    case 104: expect_input("1"); press(cancel,1); break;
    case 107: press(cancel,0); break;
    case 116: expect_input(""); press(confirm,1); break;
    case 119: press(confirm,0); break;
    case 129: expect_input("1"); BUTTON(START,1); break;
    case 134: BUTTON(START,0); break;
    case 144: expect_card("1"); key(SDLK_F7); break;
    case 153: expect_card("PXQZ1234");
        point(home.x+18,home.y-(home.header?10:15)); break;
    case 160: assert(rename_active()); type_text("no"); break;
    case 168: expect_input("NO"); key(SDLK_F10); break;
    case 177: expect_card("PXQZ1234"); point(home.x+4,home.y+4); break;
    case 184: assert(rename_active()); point(52,92); break;
    case 195: expect_input("A"); point(197,138); break;
    case 209: expect_card("A"); key(SDLK_F9); break;
    case 217: assert(rename_active()); point(176,201); break;
    case 230:
        expect_card(home.name);
        key(SDLK_F9); break;
    case 237: assert(rename_active()); type_text("nightowl"); key(SDLK_RETURN); break;
    case 276:
        expect_card("NIGHTOWL");
        printf("PASS %s %s at %d,%d. Mouse, keyboard, pad, fairy, cancel, END, restore, quicksave, badge and immediate Enter.\n",
               profiles[device].name,home.name,home.x,home.y); finish(); break;
    }
}
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    __real_SDL_RenderPresent(r);
    if (quit_sent) return;
    if (getenv("TRACE22")) {
        NameCard c; names_card(&c);
        fprintf(stderr,"frame=%d step=%d %s active=%d card=%d %s j=%x text=%d cursor=%d,%d\n",
                frames,steps,ui_owner,rename_active(),c.id,c.name,g_joy[0],ram8(0x442),ram8(0x440),ram8(0x4a0));
    }
    if (mode==10) test_card();
    if (mode==11) {
        if (steps==4) { assert(name_screen() && !rename_active()); type_text("a z7-"); }
        if (steps==7) assert(ram8(0x440)==0 && ram8(0x4a0)==1 && ram8(0x441)==21);
        if (steps==25) { expect_input("A Z7-"); key(SDLK_RETURN); }
        if (steps==28) assert(ram8(0x440)==8 && ram8(0x4a0)==4);
        if (steps==152) { assert(!name_screen() && !memcmp(g_wram+0x7a4,"A Z7-",5)); puts("PASS New Game keyboard entry and END."); finish(); }
    }
    if (mode==12) {
        NameCard c;
        assert(!names_card(&c) && !rename_active());
        if (steps==4) key(SDLK_F9);
        if (steps==14) { puts("PASS non-editable card or alternate header."); finish(); }
    }
    if (mode==13) {
        NameCard c;
        assert(!names_card(&c) && !rename_active());
        if (steps==4) { assert(names_inspect(&c) && c.id<0); key(SDLK_F9); }
        if (steps==14) { puts("PASS lock badge and blocked rename on Lord."); finish(); }
    }
    assert(++steps<286);
}
