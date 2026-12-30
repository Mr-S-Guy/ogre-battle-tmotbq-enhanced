// Compile separately against each version of the native engine. Use checks/hd38_stress.sh.
#include <assert.h>
#include <stdlib.h>
#include "platform/platform.h"
#include "platform/savestate.h"
#include "game/names.h"
#include "game/orders.h"
#include "ui/ui.h"
#include "cpu.h"
void run_frame(void);
int __wrap_headless_run(const Options *o) {
    int mode=atoi(getenv("OGRE_TEST_MASK"));
    assert(o->no_sram && o->no_mods);
    if(atoi(getenv("OGRE_TEST_WRITE"))) {
        assert(state_load(o->load_state));
        move_hint_seen=mode&1;
        if(mode&2) assert(names_set(5,"FALCON"));
        assert(history_save());
    } else {
        char stamp[48];
        assert(history_read(0,stamp,sizeof stamp)==1 && history_load(0));
    }
    uint8_t c;
    assert(move_hint_seen==(mode&1));
    if(mode&2) {
        for(int i=0;i<6;i++)assert(names_try(5*NICK_STRIDE+i,&c) && c=="FALCON"[i]);
    } else assert(!names_try(5*NICK_STRIDE,&c));
    for(int i=0;i<48;i++) {
       g_joy[0]= i>=5 && i<10 ? 0x100 : i>25 && i<30 ? 0x400 : 0;
       run_frame();
       int16_t tmp[4096];
       while (apu_take_samples(tmp,2048)>0){}
       ui_end_frame();
       assert(!cpu.stp);
       printf("FRAME %d %08X\n",i,state_hash());
    }
    return 0;
}
