// Test how far the camera actually travels, including while placing a MOVE.
#define __wrap_SDL_RenderPresent previous_present
#include "hd17.c"
#undef __wrap_SDL_RenderPresent
#include "platform/gamepad.h"
static Uint8 keys[SDL_NUM_SCANCODES];
const Uint8 *__wrap_SDL_GetKeyboardState(int *n) {
    if(n) *n=SDL_NUM_SCANCODES;
    return keys;
}
static void curve(void) {
    GamePad p={0};
    int prev=0;
    for(int v=0;v<=32767;v++) {
        pad_camera(&p,SDL_CONTROLLER_AXIS_RIGHTX,v);
        assert(!p.camera[1] && p.camera[0]>=prev && p.camera[0]<=UI_PAN_FULL);
        if(v<=8192) assert(!p.camera[0]);
        else assert(p.camera[0]>0);
        prev=p.camera[0];
    }
    assert(prev==UI_PAN_FULL);
    for(int v=32767;v>=0;v--) {
        pad_camera(&p,SDL_CONTROLLER_AXIS_RIGHTX,v);
        assert(p.camera[0]<=prev && !!p.camera[0]==(v>6554));
        prev=p.camera[0];
    }
    for(int v=0;v>=-32768;v--) {
        pad_camera(&p,SDL_CONTROLLER_AXIS_RIGHTY,v);
        assert(!p.camera[0] && p.camera[1]<=prev && p.camera[1]>=-UI_PAN_FULL);
        prev=p.camera[1];
    }
    assert(prev==-UI_PAN_FULL);
    pad_camera(&p,SDL_CONTROLLER_AXIS_RIGHTX,32767);
    assert(p.camera[0]==181 && p.camera[1]==-181);
    pad_camera(&p,SDL_CONTROLLER_AXIS_RIGHTX,3500);
    pad_camera(&p,SDL_CONTROLLER_AXIS_RIGHTY,-9900);
    assert(!p.camera[0] && p.camera[1]<0);
    for(int v=-256;v<=256;v++) {
        ui_map_reset();
        ui_pan_x=ui_pan_y=v;
        int x=0,y=0,w=0;
        for(int i=0;i<256;i++) {
            x+=ui_pan_step(PAN_FIELD_X,3); y+=ui_pan_step(PAN_FIELD_Y,6);
            w+=ui_pan_step(PAN_WORLD_X,1);
            if(!i && (v==-8 || v==8)) assert(abs(x)==1 && abs(w)==1);
        }
        assert(x==3*v && y==6*v && w==v);
    }
    ui_map_reset();
}
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    static int x,y,cx,cy,stop,distance;
    if(!quit_sent) {
        int value=atoi(getenv("TILT"));
        const char *scene=getenv("CASE");
        int world=!strcmp(scene,"world"), target=!strcmp(scene,"target");
        int a=(int16_t)ram16(world?0x80:0x7c), b=world?0:(int16_t)ram16(0x7e);
        int sx=world?ram8(0x441):ram16(0x14de), sy=world?ram8(0x4a1):ram16(0x14e0);
        if(steps==6) {
            x=a; y=b; cx=sx; cy=sy;
            if(value<0) keys[world?SDL_SCANCODE_A:SDL_SCANCODE_D]=1;
            else AXIS(RIGHTX,world?-value:value);
        }
        if(steps>6) {
            assert(!g_joy[0] && sx==cx && sy==cy && b==y);
            assert((guide_page(-1)&GUIDE_PAGE_MASK)==(world?GUIDE_WORLD:target?GUIDE_TARGET:GUIDE_PLAY));
        }
        if(steps==26) {
            distance=world?x-a:a-x;
            AXIS(RIGHTX,0);
            memset(keys,0,sizeof keys);
        }
        if(steps==32) stop=a;
        if(steps>32) assert(a==stop);
        if(steps==40) {
            printf("TRAVEL %s %d %d %d\n",scene,device,value,distance);
            if(!value && !target && !world) curve();
            finish();
        }
        assert(++steps<45);
    }
    __real_SDL_RenderPresent(r);
}
