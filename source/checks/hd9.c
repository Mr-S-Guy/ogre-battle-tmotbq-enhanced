// Real Stage 0, from the world map. No SRAM, no mods and no scripted pad.
// Check first and repeat MOVE, restoration, task completion and input ownership.
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "platform/platform.h"
#include "platform/savestate.h"
#include "game/orders.h"
#include "game/wram.h"
#include "core/hooks.h"
#include "ui/ui.h"
extern const char *ui_owner;
extern int g_ppu_skip_render;
extern void run_frame(void);
static int hints, arrivals, terrain, orders, released;

static int message(void) {
    if ((cpu.a & 255) == 0x13) ++hints;
    if ((cpu.a & 255) == 0x12) ++arrivals;
    return 0;
}
static int plaque(void) { ++terrain; return 0; }
static int submitted(void) { ++orders; return 0; }
static int committed(void) {
    assert(ram16(0x1660) == 0xffff);
    ++released;
    return 0;
}

static void frame(void) {
    int16_t sound[4096];
    g_joy[0] = 0;
    run_frame();
    while (apu_take_samples(sound,2048) > 0) {}
    ui_end_frame();
}
static void click(int x, int y, UiClick b) {
    ui_mouse_move(x,y);
    ui_mouse_click(x,y,b);
}
static void restore(const char *path) {
    assert(state_load(path));
    ui_map_reset();
    ui_pointer_leave();
    ui_begin_targets(NULL);
}

static void next_move(int cancel) {
    int n = terrain;
    for (int f=0;f<340;f++) {
        if (f==49) click(100,85,UI_CLICK_LEFT);
        if (f==149) click(109,118,UI_CLICK_LEFT);
        if (f==199) {
            assert(terrain==n+1 && ui_dialog_active() && !ui_map_active());
            click(53,53,UI_CLICK_LEFT);
        }
        if (f==269) {
            assert(ui_map_active() && !ui_dialog_active());
            click(53,53,cancel ? UI_CLICK_RIGHT : UI_CLICK_LEFT);
        }
        frame();
    }
    assert(hints==1 && terrain==n+1);
}

int __wrap_headless_run(const Options *o) {
    const char *checkpoint=getenv("CHECKPOINT");
    assert(o->no_sram && o->no_mods && o->load_state && checkpoint);
    hook_register(HOOK_KEY(5,0x9a68,1,0),message,"observe messages");
    hook_register(HOOK_KEY(2,0x8505,1,0),plaque,"observe terrain");
    hook_register(HOOK_KEY(0,0xadde,1,0),submitted,"observe order");
    hook_register(HOOK_KEY(0,0xae01,1,0),committed,"observe finish");
    g_ppu_skip_render=1;
    restore(o->load_state);
    assert(!move_hint_seen);
    move_hint_seen=1; // A previous run should not suppress this stage's first hint.
    for(int f=11000;f<12150;f++) {
        if(f==11000)click(128,100,UI_CLICK_RIGHT);
        if(f==11200)click(196,104,UI_CLICK_LEFT);
        frame();
    }
    assert(ui_map_active() && !move_hint_seen && !ram8(0x15fc));
    int ux=ram16(0x14ed),uy=ram16(0x1517),first=0;
    for(int f=0;f<=2180;f++) {
        if(f==30) click(131,116,UI_CLICK_LEFT);
        if(f==80) click(109,118,UI_CLICK_LEFT);
        if(f==130) {
            assert(terrain==1 && ui_dialog_active() && !ui_map_active());
            click(105,60,UI_CLICK_LEFT);
        }
        if(f==230) {
            assert(move_hint_seen && hints==1 && ui_dialog_active() && !ui_map_active());
            click(105,60,UI_CLICK_LEFT);
        }
        if(f==330) click(105,60,UI_CLICK_LEFT);
        if(f==2030) {
            assert(arrivals==1 && ui_dialog_active());
            click(100,100,UI_CLICK_LEFT);
        }
        if(f==2130)ui_mouse_move(100,3);
        if(f==2145)ui_mouse_move(100,100);
        frame();
        if(f>=330 && !first && (ram16(0x14ed)!=ux || ram16(0x1517)!=uy)) first=f-330;
    }
    assert(orders==1 && released==1 && first>0 && first<60);
    printf("PASS first instruction, first visible movement after %d frames and normal arrival message.\n",first);
    assert(state_save(checkpoint));
    next_move(0);
    assert(orders==2 && released==2 && ram8(0x19a6)>0);
    puts("PASS two moves, two terrain boxes and one tutorial instruction.");
    restore(o->load_state);
    assert(!move_hint_seen);
    restore(checkpoint);
    assert(move_hint_seen);
    next_move(1);
    assert(orders==2 && released==2 && !ram8(0x19a6));
    puts("PASS stage entry reset, earlier and later saves, repeated MOVE after reload and cancel.");
    return 0;
}
