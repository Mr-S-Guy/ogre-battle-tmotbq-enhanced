// End-to-end test entry point. Real cards and real saves are staged by
// hd22.sh in a private temporary user directory.
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include "core/cpu.h"
#include "platform/platform.h"
#include "platform/savestate.h"
#include "game/wram.h"
#include "game/names.h"
#include "game/name_session.h"
#include "ui/ui.h"
void run_frame(void);
static void tick(void) {
    int16_t buf[4096];
    run_frame();
    ui_end_frame();
    while (apu_take_samples(buf,2048)) {}
}
static void snapshot(uint8_t *data) {
    StateIO s={data,0,1<<20,1,0};
    snes_state(&s); ppu_state(&s); dma_state(&s); apu_state(&s);
    assert(!s.err);
}
int __wrap_headless_run(const Options *o) {
    assert(state_load(o->load_state));
    if (getenv("CONTINUED")) {
        NameCard c;
        for (int i=0;i<6;i++) tick();
        assert(names_card(&c) && c.id==5 && c.changed && !strcmp(c.name,"STARGAZE"));
        for (int k=0;k<8;k++) assert(ram8(c.tile+2*k)=="STARGAZE"[k]);
        puts("PASS cold boot, Continue, Edit Units and native tile spelling after save.");
        return 0;
    }
    assert(names_allowed(5) && !names_allowed(0) && !names_allowed(-1) && !names_allowed(100));
    assert(names_set(5,""));
    assert(!names_set(5,"123456789") && !names_set(5,"@") && !names_set(5," "));
    // Give a generic slot a fixed story pointer, then a Lord class.
    uint8_t backup[3]={ram8(0x7bf),ram8(0xc88),ram8(0xc89)};
    g_wram[0xc88]=3; g_wram[0xc89]=0xb9;
    assert(!names_allowed(5) && !rename_begin(5));
    g_wram[0xc88]=backup[1]; g_wram[0xc89]=backup[2];
    g_wram[0x7bf]=78; assert(!names_allowed(5) && !names_set(5,"NO"));
    g_wram[0x7bf]=0; assert(!names_allowed(5));
    g_wram[0x7bf]=backup[0];
    puts("PASS Lord, story pointer, Lord class, empty slot, invalid IDs and invalid text blocked.");
    static uint8_t a[1<<20],b[1<<20];
    snapshot(a);
    assert(rename_begin(5));
    name_type("stargaze\n");
    for(int i=0;i<90 && !rename_done();i++) tick();
    assert(rename_done() && rename_return());
    snapshot(b);
    assert(!memcmp(a,b,sizeof a));
    assert(state_save(getenv("NAMED_STATE")));
    puts("PASS CPU, timing, WRAM, SRAM, video, DMA and audio state match after the rename.");
    return 0;
}
