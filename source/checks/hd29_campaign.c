// Test only. Load an independent world map checkpoint for each stage.
// Substitute the location label at confirmation, never a player's save.
// This exercises scene entry and local controls, not prerequisite flags.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform/platform.h"
#include "platform/savestate.h"
#include "core/snes.h"
#include "core/wide.h"
#include "game/wram.h"
#include "game/guide_page.h"
#include "ui/ui.h"
extern void run_frame(void);
extern const char *ui_owner;
static void tick(unsigned keys,int x,int y) {
    int16_t abuf[4096];
    g_joy[0]=keys;
    ui_pan_x=x; ui_pan_y=y;
    run_frame();
    while (apu_take_samples(abuf,2048)>0) {}
    ui_end_frame();
}
static void inspect(int id,int f) {
    fprintf(stderr,"stage %d at %d, current %d mode %d/%d/%d, owner %s guide %d map %d rows %d, camera %d,%d\n",
            id,f,ram8(0x15fc),ram8(0xca),ram8(0xcb),ram8(0xcc),ui_owner,guide_page(-1)&255,
            ui_map_active(),wide_rows,ram16(0x7c),ram16(0x7e));
}
int __wrap_headless_run(const Options *o) {
    const int id=atoi(getenv("MAP_ID"));
    const char *save=getenv("SNAPSHOT");
    assert(id>=0 && id<30 && save && o->no_sram && o->no_mods && o->load_state);
    wide_capture=1;
    int intro=0,hud=0,f,stable=0;
    for(f=0;f<6000;f++) {
        // $0412 is the label consumed by the stock confirm routine.
        if(f>=4 && f<14) ram8_set(0x412,id+11);
        int ok=(f>=6 && f<13) || (f>=1800 && f%30<4 && !ui_map_active() && ui_dialog_active());
        tick(ok?0x80:0,0,0);
        if (wide_rows>32 && wide_stage_hud) {
            if(!ui_margin) ui_change_margin(71);
            if(!ui_map_active()) ++intro;
            ++hud;
        }
        if (wide_rows>32 && ui_map_active() && (guide_page(-1)&255)==GUIDE_PLAY) ++stable;
        else stable=0;
        if (stable>=12) break;
        if (f%800==799) inspect(id,f);
    }
    inspect(id,f);
    if (f>=6000 || ram8(0x15fc)!=id || !hud || !ui_margin) return 2;
    assert(state_save(save));
    uint32_t replay[36];
    for(int round=0;round<2;round++) {
        if(round) {
            assert(state_load(save));
            ui_map_reset(); ui_pointer_leave();
        }
        for(int i=0;i<36;i++) {
            tick(0,0,0);
            if(!round) replay[i]=state_hash();
            else if(replay[i]!=state_hash()) {
                fprintf(stderr,"FAIL stage %d replay at %d\n",id,i);return 3;
            }
        }
    }
    int x=ram16(0x7c),y=ram16(0x7e),cx=ram16(0x14de),cy=ram16(0x14e0),motion=0;
    for(int i=0;i<96;i++) {
        if(i==32) ui_change_margin(0);
        if(i==64) ui_change_margin(71);
        int dx=(i<24?48:i<48?-96:i<72?UI_PAN_FULL:-UI_PAN_FULL);
        tick(0,dx,i<48?0:dx);
        if (ram16(0x7c)!=x || ram16(0x7e)!=y) motion++;
        if (ram16(0x14de)!=cx || ram16(0x14e0)!=cy || wide_rows<32 || !ui_map_active()) {
            fprintf(stderr,"FAIL map interaction frame %d\n",i);inspect(id,f+i);return 4;
        }
    }
    if(!motion) return 5;
    printf("PASS stage %02d entry %d frames, intro %d HUD frames, width switch, pan, fixed cursor, 36-frame save replay.\n",id,f+1,intro);
    return 0;
}
