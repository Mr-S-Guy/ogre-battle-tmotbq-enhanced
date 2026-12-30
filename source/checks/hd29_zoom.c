// Measure camera movement before and after the normal R-button zoom.
#define __wrap_headless_run enter_map
#include "hd29_campaign.c"
#undef __wrap_headless_run
#include "platform/gamepad.h"
int __wrap_headless_run(const Options *o) {
    assert(o->no_mods && o->no_sram && o->load_state);
    const char *snap=getenv("SNAPSHOT");
    assert(snap);
    wide_capture=1;
    ui_change_margin(71);
    int tilt[]={0,9830,16384,24576,32767};
    for(int z=0;z<2;z++) {
        assert(state_load(o->load_state));
        ui_map_reset(); ui_pointer_leave(); ui_begin_targets(NULL);
        for(int f=0;f<115;f++) tick(z && f>=16 && f<28?0x10:0,0,0);
        int scale=ram16(0x14bb);
        printf("Battlefield zoom scale %d/256\n",scale); fflush(stdout);
        assert(z?scale>128:scale==128);
        assert(state_save(snap));
        for(int y=0;y<2;y++) {
            int prev=-1;
            for(int i=0;i<5;i++) {
                assert(state_load(snap));
                ui_map_reset(); ui_pointer_leave(); ui_begin_targets(NULL);
                for(int f=0;f<15;f++) tick(0,0,0);
                GamePad pad={0};
                pad_camera(&pad,y?SDL_CONTROLLER_AXIS_RIGHTY:SDL_CONTROLLER_AXIS_RIGHTX,y?-tilt[i]:tilt[i]);
                int x0=(int16_t)ram16(0x7c),y0=(int16_t)ram16(0x7e);
                int sx=ram16(0x14de),sy=ram16(0x14e0);
                for(int f=0;f<20;f++) tick(0,pad.camera[0],pad.camera[1]);
                int dx=(int16_t)ram16(0x7c)-x0,dy=y0-(int16_t)ram16(0x7e);
                assert(sx==ram16(0x14de) && sy==ram16(0x14e0));
                int dist=y?dy:dx;
                printf("%c tilt=%d distance=%d\n",y?'Y':'X',tilt[i],dist); fflush(stdout);
                if((y?dx:dy)!=0 || dist<=prev || (!i && dist)) return 2;
                prev=dist;
            }
        }
    }
    puts("PASS increasing horizontal and vertical travel at both zooms, with a fixed pointer.");
    return 0;
}
