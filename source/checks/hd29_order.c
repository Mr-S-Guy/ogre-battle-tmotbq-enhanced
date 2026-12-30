// Confirm the projected destination with the physical button for each layout.
#define __wrap_SDL_RenderPresent travel_present
#include "hd17.c"
#undef __wrap_SDL_RenderPresent
static Uint8 held_keys[SDL_NUM_SCANCODES];
const Uint8 *__wrap_SDL_GetKeyboardState(int *n) {
    if(n) *n=SDL_NUM_SCANCODES;
    return held_keys;
}
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    static int x,cx,cy,dx,dy,ux,uy,hit,first,stop,changes;
    int a=(int16_t)ram16(0x7c);
    if(!quit_sent) {
        if(steps==6) {
            x=stop=a; cx=ram16(0x14de); cy=ram16(0x14e0);
            AXIS(RIGHTX,-9830);
        }
        if(steps>6 && steps<=126) {
            assert(ram16(0x14de)==cx && ram16(0x14e0)==cy);
            assert((guide_page(-1)&255)==GUIDE_TARGET);
            if(stop!=a) { changes++; stop=a; }
        }
        if(steps==126) {
            fprintf(stderr,"Light tilt moved %d steps in %d updates.\n",x-a,changes);
            assert(x>a && changes>1);
            AXIS(RIGHTX,0);
        }
        if(steps==135) stop=a;
        if(steps==142) {
            assert(a==stop);
            dx=ram16(0x14e2); dy=ram16(0x14e4);
            ux=ram16(0x14ed); uy=ram16(0x1517);
            fprintf(stderr,"Target %d,%d at %d,%d\n",dx,dy,cx,cy);
            if(profiles[device].south) BUTTON(A,1); else BUTTON(B,1);
        }
        if(steps==146) {
            if(profiles[device].south) BUTTON(A,0); else BUTTON(B,0);
        }
        if(steps>142 && !hit && ram8(0x19a6)) {
            fprintf(stderr,"Committed destination %d,%d\n",ram16(0x1905)/16,ram16(0x192d)/16);
            assert(ram16(0x1905)==dx*16 && ram16(0x192d)==dy*16);
            hit=1;
        }
        if(hit && !first && (ram16(0x14ed)!=ux || ram16(0x1517)!=uy)) first=steps-142;
        if(steps==252) {
            assert(hit && first && first<110 && stop==a);
            printf("PASS %s %s, gentle tilt, confirm, precise order and movement after %d frames.\n",
                   profiles[device].name,ui_margin?"wide":"original",first);
            finish();
        }
        assert(++steps<260);
    }
    __real_SDL_RenderPresent(r);
}
