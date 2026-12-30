// Exercise the actual SDL and map paths, including release, not joystick clicks.
#define __wrap_SDL_RenderPresent previous_present
#define __wrap_run_frame count_frame
#include "hd17.c"
#undef __wrap_run_frame
#undef __wrap_SDL_RenderPresent

static int px,py;
static Uint8 keys[SDL_NUM_SCANCODES];
const Uint8 *__wrap_SDL_GetKeyboardState(int *n) {
    if(n) *n=SDL_NUM_SCANCODES;
    return keys;
}
void __wrap_run_frame(void) {
    // HD28 checks direction. HD29 measures analog travel separately.
    px=(ui_pan_x>0)-(ui_pan_x<0); py=(ui_pan_y>0)-(ui_pan_y<0);
    count_frame();
}
static void map_stick(int target) {
    static int x,y,cx,cy;
    int a=(int16_t)ram16(0x7c), b=(int16_t)ram16(0x7e);
    if(steps>6 && steps<=116) {
        assert(!g_joy[0] && ram16(0x14de)==cx && ram16(0x14e0)==cy);
        assert((guide_page(-1)&GUIDE_PAGE_MASK)==(target?GUIDE_TARGET:GUIDE_PLAY));
    }
    switch(steps) {
    case 6: x=a; y=b; cx=ram16(0x14de); cy=ram16(0x14e0);
        AXIS(RIGHTX,4000); AXIS(RIGHTY,-3500); break;
    case 13: assert(!px && !py && x==a && y==b); AXIS(RIGHTX,25000); break;
    case 31: assert(px==1 && !py && a>x && y==b); x=a; AXIS(RIGHTX,-25000); break;
    case 49: assert(px==-1 && !py && a<x && y==b); x=a; AXIS(RIGHTX,0); AXIS(RIGHTY,-25000); break;
    case 67: assert(!px && py==-1 && b<y && x==a); y=b; AXIS(RIGHTY,25000); break;
    case 85: assert(!px && py==1 && b>y && x==a); y=b; AXIS(RIGHTX,-22000); AXIS(RIGHTY,-22000); break;
    case 100: assert(px==-1 && py==-1 && a<x && b<y); AXIS(RIGHTX,0); AXIS(RIGHTY,0); break;
    case 106: x=a; y=b; break;
    case 116: assert(!px && !py && x==a && y==b); AXIS(LEFTX,24000); break;
    case 132: assert(ram16(0x14de)>cx && ram16(0x14e0)==cy); AXIS(LEFTX,0);
        printf("PASS %s %s %s, right stick X/Y, diagonal, drift, release, fixed pointer, left stick.\n",
               profiles[device].name,ui_margin?"wide":"original",target?"movement order":"battlefield");
        finish(); break;
    }
}
static void world_stick(int wide) {
    static int x,cx,cy;
    int a=(int16_t)ram16(0x80);
    if(steps>5 && steps<=74) {
        assert(!g_joy[0] && ram8(0x441)==cx && ram8(0x4a1)==cy);
        assert((guide_page(-1)&GUIDE_PAGE_MASK)==GUIDE_WORLD);
    }
    switch(steps) {
    case 5: x=a; cx=ram8(0x441); cy=ram8(0x4a1); AXIS(RIGHTX,-24000); break;
    case 21: assert(wide?a==x:a<x); x=a; AXIS(RIGHTX,0); AXIS(RIGHTY,-24000); break;
    case 36: assert(a==x); AXIS(RIGHTY,24000); break;
    case 51: assert(a==x); AXIS(RIGHTY,0); AXIS(RIGHTX,24000); break;
    case 67: assert(wide?a==x:a>x); AXIS(RIGHTX,0); break;
    case 74: AXIS(LEFTX,-24000); break;
    case 84: assert(ram8(0x441)<cx); AXIS(LEFTX,0);
        printf("PASS %s %s world map, horizontal camera where scrollable, fixed hand, left stick.\n",
               profiles[device].name,wide?"unfolded":"original");
        finish(); break;
    }
}
static void guard_test(void) {
    static int f,x,y;
    switch(steps) {
    case 3: AXIS(RIGHTX,7800); break;
    case 6: assert(!px); AXIS(RIGHTX,23000); keys[SDL_SCANCODE_D]=1; break;
    case 9: assert(px==1 && !py); keys[SDL_SCANCODE_D]=0; AXIS(RIGHTX,12000); break;
    case 12: assert(px==1); keys[SDL_SCANCODE_A]=1; break;
    case 15: assert(!px); keys[SDL_SCANCODE_A]=0; AXIS(RIGHTX,6000); break;
    case 18: assert(!px); focused=0; AXIS(RIGHTY,-24000); break;
    case 21: assert(!py); AXIS(RIGHTY,0); focused=1; break;
    case 25: BUTTON(GUIDE,1); AXIS(RIGHTX,22000); break;
    case 28: assert(!px); BUTTON(GUIDE,0); AXIS(RIGHTX,0); break;
    case 31: f=frames; x=ram16(0x7c); y=ram16(0x7e); LT(1); break;
    case 34: AXIS(RIGHTY,22000); break;
    case 39: assert(frames==f && x==ram16(0x7c) && y==ram16(0x7e)); AXIS(RIGHTY,0); LT(0); break;
    case 44: assert(frames>f && !py && x==ram16(0x7c) && y==ram16(0x7e));
        AXIS(RIGHTX,22000); AXIS(LEFTY,-22000); break;
    case 48: assert(px==1 && !py && g_joy[0]==0x0800); AXIS(LEFTY,0);
        SDL_JoystickClose(stick); assert(!SDL_JoystickDetachVirtual(index_of_stick)); break;
    case 53: assert(!px && !py && !g_joy[0]);
        printf("PASS %s camera thresholds, mixed input, focus, modifier, guide freeze, simultaneous sticks and disconnect.\n",profiles[device].name);
        finish(); break;
    }
}
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    const char *s=getenv("CASE");
    if (!quit_sent) {
        if(!strcmp(s,"guard")) guard_test();
        else if(!strcmp(s,"world")) world_stick(mode==5);
        else map_stick(!strcmp(s,"target"));
        assert(++steps<140);
    }
    __real_SDL_RenderPresent(r);
}
