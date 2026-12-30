// Real SDL frontend, virtual pads, scripted direction changes, no local settings.
#define __wrap_SDL_RenderPresent older_present
#include "hd17.c"
#undef __wrap_SDL_RenderPresent
#include "game/guide_page.h"

static Uint8 held_keys[SDL_NUM_SCANCODES];
const Uint8 *__wrap_SDL_GetKeyboardState(int *n) {
    if(n)*n=SDL_NUM_SCANCODES;
    return held_keys;
}
// Separate audio tests run with a queue. Here measure every presentation
// without timing-dependent fallback skips on slow test machines.
SDL_AudioDeviceID __wrap_SDL_OpenAudioDevice(const char *n,int c,const SDL_AudioSpec *w,SDL_AudioSpec *h,int a) {
    (void)n;(void)c;(void)w;(void)h;(void)a;
    return 0;
}
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    static int last,changes,initial_x,initial_y,old_sel,first,prev,run;
    int rate=atoi(getenv("RATE"));
    int scene=atoi(getenv("POINTER"));
    int n=steps++;
    if(!quit_sent && n>=7) {
        if(getenv("CHANGE_RATE")) {
            rate=n>39?1:n>30?2:n>21?3:n>11?4:1;
            if(n==11)key(SDLK_4);
            if(n==21)key(SDLK_3);
            if(n==30)key(SDLK_2);
            if(n==39)key(SDLK_1);
        }
        if(frames-last!=rate){
            fprintf(stderr,"Update %d scene %d, expected %dx got %d\n",n,scene,rate,frames-last);
            abort();
        }
        if(scene<=2) {
            int x=scene==2 ? ram8(0x441) : ram16(RAM_MAPCUR_X);
            int y=scene==2 ? ram8(0x4a1) : ram16(RAM_MAPCUR_Y);
            if(n==7) {initial_x=x;initial_y=y;}
            if(scene==1)assert((guide_page(-1)&255)==GUIDE_TARGET);
            if(scene==2)assert(ui_world_active);
            printf("%d %d %d %d\n",n,x,y,ram8(RAM_MAPCUR_SPEED));
            switch(n) {
            case 9:
                if(!scene) BUTTON(DPAD_RIGHT,1); else BUTTON(DPAD_LEFT,1);
                BUTTON(DPAD_DOWN,1);break;
            case 27:
                assert(abs(x-initial_x)>20 && y-initial_y>20);
                BUTTON(DPAD_RIGHT,0);BUTTON(DPAD_LEFT,0);BUTTON(DPAD_DOWN,0);break;
            case 31: AXIS(LEFTX,!scene?-30000:30000);AXIS(LEFTY,-30000);break;
            case 45: AXIS(LEFTX,0);AXIS(LEFTY,0);break;
            case 48: held_keys[SDL_SCANCODE_DOWN]=1;break;
            case 49: held_keys[SDL_SCANCODE_DOWN]=0;break;
            case 52: held_keys[SDL_SCANCODE_LEFT]=1;break;
            case 57: held_keys[SDL_SCANCODE_LEFT]=0;break;
            case 60: finish();break;
            }
        } else if(scene>=5) {
            int camera=(int16_t)ram16(0x7c),x=ram16(RAM_MAPCUR_X),y=ram16(RAM_MAPCUR_Y);
            if(n==7) { initial_x=x;initial_y=y;prev=first=camera; }
            // At this zoom the native camera moves at most three units.
            assert(prev-camera>=0 && prev-camera<=3 && y==initial_y);
            if(scene==5) {
                assert(x==initial_x);
                if(n==9) AXIS(RIGHTX,-9830);
                if(n==129) {
                    printf("light tilt %d\n",first-camera);
                    assert(first-camera>=3 && first-camera<=7);
                    AXIS(RIGHTX,-32767);first=camera;
                }
                if(n==155) {
                    assert(first-camera>=48 && first-camera<=78);
                    AXIS(RIGHTX,0);
                }
            } else {
                if(n==9)BUTTON(DPAD_LEFT,1);
                if(n==62) {
                    assert(x==8 && first-camera>=48);
                    BUTTON(DPAD_LEFT,0);
                }
            }
            int release=scene==5?155:62;
            if(n>release+2) assert(camera==prev);
            if(n==release+9) finish();
            prev=camera;
        } else {
            int sel=scene==3 ? ram8(RAM_WIDGET_FOCUS) : ram8(RAM_BATTLE_CMD_SEL);
            if(n==9) { old_sel=sel; BUTTON(DPAD_RIGHT,1); }
            if(n>9 && sel!=old_sel) {
                if(changes==0)first=n;
                else if(changes==1) {
                    assert(n-first==(scene==3 ? 16:20));
                } else assert(n-prev==6);
                ++changes;prev=n;old_sel=sel;
                printf("change %d %d\n",n,sel);
            }
            if(n==63) { BUTTON(DPAD_RIGHT,0);run=changes; }
            if(n==68) { assert(run>=6 && changes<=run+1); finish(); }
        }
    }
    last=frames;
    __real_SDL_RenderPresent(r);
    assert(n<170);
}
