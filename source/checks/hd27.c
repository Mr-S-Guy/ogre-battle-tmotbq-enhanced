// End-to-end SDL input checks using the game's own interactive scenes.
#define __wrap_SDL_RenderPresent previous_present
#include "hd17.c"
#undef __wrap_SDL_RenderPresent
#include "game/names.h"
#include "game/name_session.h"

static Uint8 keys[SDL_NUM_SCANCODES];
const Uint8 *__wrap_SDL_GetKeyboardState(int *n) {
    if(n) *n=SDL_NUM_SCANCODES;
    return keys;
}
#define K(x) keys[SDL_SCANCODE_##x]
static void keyboard(int down) {
    SDL_Event e={.type=down?SDL_KEYDOWN:SDL_KEYUP};
    e.key.keysym.sym=SDLK_SPACE;
    assert(SDL_PushEvent(&e)>0);
}
static void side(int button,int down) {
    SDL_Event e={.type=down?SDL_MOUSEBUTTONDOWN:SDL_MOUSEBUTTONUP};
    e.button.button=button; e.button.x=130; e.button.y=82;
    assert(SDL_PushEvent(&e)>0);
}
static void typed(const char *s) {
    SDL_Event e={.type=SDL_TEXTINPUT};
    SDL_strlcpy(e.text.text,s,sizeof e.text.text);
    assert(SDL_PushEvent(&e)>0);
}
static void hold_test(SDL_Renderer *r,int clock) {
    static int f,origin;
    if (clock) {
        switch (steps) {
        case 1: assert(!ram8(0x14eb)); BUTTON(START,1); break;
        case 10: assert(ram8(0x14eb)); BUTTON(START,0); break;
        case 14: origin=ram16(0x1571); f=frames; keyboard(1); break;
        case 19: assert(f==frames); guide_inspect_page(r,7,0,GUIDE_PLAY|GUIDE_CLOCK); keyboard(0); break;
        case 26: assert(frames>f && ram8(0x14eb)); f=frames; LT(1); break;
        case 31: assert(f==frames); guide_inspect_page(r,device,0,GUIDE_PLAY|GUIDE_CLOCK); LT(0); break;
        case 42:
            assert(frames>f && ram8(0x14eb) && ram16(0x1571)==origin);
            printf("PASS %s map pause survives keyboard and controller guides with the clock stopped.\n",profiles[device].name);
            finish(); break;
        }
        return;
    }
    switch(steps) {
    case 2: f=frames; keyboard(1); break;
    case 4: assert(frames==f); K(TAB)=1; LT(1); break;
    case 7: assert(frames==f && !fast); guide_inspect_page(r,device,0,GUIDE_PLAY); keyboard(0); break;
    case 9: assert(frames==f && !fast); K(TAB)=0; LT(0); break;
    case 12: assert(frames>f); f=frames; key(SDLK_p); break;
    case 14: assert(frames==f); keyboard(1); break;
    case 17: guide_inspect_page(r,7,0,GUIDE_PLAY|GUIDE_PAUSED); keyboard(0); break;
    case 20: assert(frames==f); LT(1); break;
    case 22: guide_inspect_page(r,device,0,GUIDE_PLAY|GUIDE_PAUSED); LT(0); break;
    case 25: assert(frames==f); key(SDLK_p); break;
    case 29: assert(frames>f); f=frames; LT(1); break;
    case 31: BUTTON(A,1); break;
    case 33: BUTTON(A,0); LT(0); break;
    case 35: assert(frames==f); keyboard(1); break;
    case 38: assert(frames==f); keyboard(0); break;
    case 40: assert(frames==f); LT(1); break;
    case 43: BUTTON(A,1); break;
    case 45: BUTTON(A,0); break;
    case 48: assert(frames==f); LT(0); break;
    case 50: assert(frames>f); f=frames; side(SDL_BUTTON_X2,1); break;
    case 51: assert(frames==f+1);f=frames;side(SDL_BUTTON_X2,0);keyboard(1);key(SDLK_p); break;
    case 53: keyboard(0); break;
    case 56: assert(frames==f); LT(1); break;
    case 58: LT(0); break;
    case 61: assert(frames==f); side(SDL_BUTTON_X2,1);key(SDLK_p); break;
    case 63: side(SDL_BUTTON_X2,0); assert(frames>f);
        printf("PASS %s overlap, Tab, P, unused side button, trigger pause and deferred resume.\n",profiles[device].name);
        finish();break;
    }
}
static void pan_test(int target) {
    static int x,y,cx,cy;
    int a=(int16_t)ram16(0x7c), b=(int16_t)ram16(0x7e);
    if (steps>6 && steps<=123) {
        assert(!g_joy[0] && ram16(0x14de)==cx && ram16(0x14e0)==cy);
        assert((guide_page(-1)&255)==(target?GUIDE_TARGET:GUIDE_PLAY));
    }
    switch(steps) {
    case 6: x=a; y=b; cx=ram16(0x14de); cy=ram16(0x14e0);
        K(1)=K(2)=K(3)=K(4)=1; break;
    case 13: assert(x==a && y==b); K(1)=K(2)=K(3)=K(4)=0; K(D)=1; break;
    case 31: assert(a>x && y==b); x=a; K(D)=0; K(A)=1; break;
    case 49: assert(a<x && y==b); x=a; K(A)=0; K(W)=1; break;
    case 67: assert(b<y && x==a); y=b; K(W)=0; K(S)=1; break;
    case 85: assert(b>y && x==a); y=b; K(S)=0; K(A)=K(W)=1; break;
    case 100: assert(a<x && b<y); K(D)=K(S)=1; break;
    case 105: x=a;y=b;break;
    case 112: assert(x==a && y==b); K(D)=K(S)=K(A)=K(W)=0; break;
    case 123: assert(x==a && y==b); K(RIGHT)=1; break;
    case 141: assert(ram16(0x14de)>cx && ram16(0x14e0)==cy); K(RIGHT)=0;
        printf("PASS %s %s, WASD all axes, diagonal, opposite keys, idle 1-4, fixed pointer and arrows.\n",
               target?"movement order":"battlefield",ui_margin?"wide":"original");
        finish();break;
    }
}
static void world_test(int wide) {
    static int x,cx,cy;
    int a=(int16_t)ram16(0x80);
    if(steps>5 && steps<=74) {
        assert(!g_joy[0] && ram8(0x441)==cx && ram8(0x4a1)==cy);
        assert((guide_page(-1)&255)==GUIDE_WORLD);
    }
    switch(steps) {
    case 5: x=a; cx=ram8(0x441); cy=ram8(0x4a1); K(A)=1; break;
    case 21: assert(wide?a==x:a<x); x=a; K(A)=0; K(W)=1;break;
    case 36: assert(a==x); K(W)=0; K(S)=1;break;
    case 51: assert(a==x); K(S)=0; K(D)=1;break;
    case 67: assert(wide?a==x:a>x); K(D)=0;break;
    case 74: K(LEFT)=1;break;
    case 84: assert(ram8(0x441)<cx); K(LEFT)=0;
        printf("PASS %s world map, fixed hand on WASD and arrow control.\n",wide?"unfolded":"scrollable");
        finish();break;
    }
}
static void text_is(const char *s) {
    unsigned n=strlen(s);
    assert(name_screen() && ram8(0x442)==n);
    for (unsigned i=0;i<n;i++)
        assert(ram8(0x85a+2*i)==s[i] && ram8(0x87b+i)==s[i]);
    assert(!ram8(0x85a+2*n) && !ram8(0x87b+n));
}
static void erase_test(int rename) {
    static unsigned char after[10][8*sizeof(uint32_t)];
    int back=profiles[device].south?SDL_CONTROLLER_BUTTON_B:SDL_CONTROLLER_BUTTON_A;
    switch(steps) {
    case 4: if(rename) key(SDLK_F9); break;
    case 13: assert(name_screen() && rename_active()==rename);
        BUTTON(X,1); break;
    case 16: BUTTON(X,0); break;
    case 18: assert(name_screen() && rename_active()==rename && !ram8(0x442));
        typed("QW");break;
    case 30: text_is("QW");
        for (int i=0;i<10;i++) memcpy(after[i],g_framebuf+(23+i)*256+112,sizeof after[i]);
        typed("E");break;
    case 40: {
        text_is("QWE");
        int changed=0;
        for(int i=0;i<10;i++) changed|=!!memcmp(after[i],g_framebuf+(23+i)*256+112,sizeof after[i]);
        assert(changed);
        key(SDLK_BACKSPACE);break;
    }
    case 49: text_is("QW");
        for(int i=0;i<10;i++) assert(!memcmp(after[i],g_framebuf+(23+i)*256+112,sizeof after[i]));
        typed("ASD");break;
    case 64: text_is("QWASD"); BUTTON(X,1);break;
    case 73: text_is("QWAS"); BUTTON(X,0);break;
    case 78: text_is("QWAS"); press(back,1);break;
    case 82: press(back,0);break;
    case 88: text_is("QWA"); typed("RF");key(SDLK_BACKSPACE);break;
    case 100: text_is("QWAR");
        if(rename) typed("1234");
        else key(SDLK_RETURN);
        break;
    case 121: if(rename) { text_is("QWAR1234"); BUTTON(X,1); } break;
    case 125: if(rename) BUTTON(X,0); break;
    case 134: if(rename) { text_is("QWAR123"); key(SDLK_RETURN); } break;
    case 177: {
        if(rename) {
            NameCard c;assert(!rename_active() && names_card(&c) && !strcmp(c.name,"QWAR123"));
        } else assert(!memcmp(g_wram+0x7a4,"QWAR",5));
        printf("PASS %s %s, Backspace restored the blank tile, dedicated and alternate erase, empty field and final spelling.\n",
            profiles[device].name,rename?"Rename":"New Game");
        finish();break;
    }
    }
}
static void remap(void) {
    static int x,cx;
    switch(steps) {
    case 2: x=ram16(0x7c); cx=ram16(0x14de); K(F)=K(RIGHT)=1; break;
    case 16: assert(g_joy[0]==0x4100 && ram16(0x7c)>x && ram16(0x14de)==cx); K(F)=K(RIGHT)=0; break;
    case 21: K(E)=1; break;
    case 28: assert(g_joy[0]==0x10); K(E)=0;break;
    case 79: assert(ram16(0x14bb)==0x180); K(E)=1;break;
    case 91: K(E)=0;break;
    case 147: assert(ram16(0x14bb)==0x80); K(Q)=1;break;
    case 156: assert(g_joy[0]==0x20); K(Q)=0;break;
    case 184: assert(ram16(0x600)==0x120f && ram16(0x602)==0x24a0); K(Z)=1;break;
    case 196: K(Z)=0;break;
    case 226: assert(ui_map_active()); K(R)=1; break;
    case 236: assert(g_joy[0]==0x40); K(R)=0;break;
    case 270: assert(ram8(0x420)==0x16 && ram8(0x424)==6 && ram8(0x4b2)==9);
        puts("PASS F plus arrows, E zoom both ways, Q unit list and R map menu."); finish();break;
    }
}
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    const char *s=getenv("CASE");
    if (!quit_sent) {
        if (!strcmp(s,"hold") || !strcmp(s,"clock")) hold_test(r,!strcmp(s,"clock"));
        else if (!strcmp(s,"world")) world_test(mode==5);
        else if (!strcmp(s,"keys")) remap();
        else if (!strcmp(s,"new") || !strcmp(s,"rename")) erase_test(!strcmp(s,"rename"));
        else pan_test(!strcmp(s,"target"));
        assert(++steps<276);
    }
    __real_SDL_RenderPresent(r);
}
