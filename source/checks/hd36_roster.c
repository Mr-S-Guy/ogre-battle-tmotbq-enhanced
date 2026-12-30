// On a throw-away copy of a real army, use the installed name selector,
// duplicate check and store for each original class. No external name list.
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "core/cpu.h"
#include "core/hooks.h"
#include "platform/platform.h"
#include "platform/savestate.h"
#include "game/wram.h"
#include "game/names.h"
#include "game/name_session.h"
#include "ui/ui.h"
enum { RAW=0x7ba, PTR=0xc7e, SLOT=97 };
static void place(int id,int raw,unsigned name) {
    g_wram[RAW+id]=raw;
    g_wram[PTR+id*2]=name;
    g_wram[PTR+id*2+1]=name>>8;
}
static unsigned word(int index) {
    const uint8_t *p=g_rom+0x88000+2*index;
    return p[0]+256*p[1];
}
static int custom(int slot) {
    unsigned ptr=ram16(PTR+2*slot);
    uint8_t b;
    int visible=names_label(2,0x8a9f,2*slot,ptr)!=ptr;
    assert(!!names_try(slot*NICK_STRIDE,&b)==visible);
    return visible;
}
static int assign(int raw) {
    // Entry to the native name generator, before the random index draw.
    cpu=(Cpu){.db=3,.pb=3,.pc=0xee2f,.s=0x1ef0,.x=SLOT*2};
    g_wram[RAW+SLOT]=raw;
    for(int i=0;i<5000;i++) {
        uint32_t key=cpu_key();
        HookFn hook=hook_find(key);
        if(hook)assert(!hook());
        if(key==HOOK_KEY(3,0xeea2,0,0)) {
            assert(hook && cpu.x==SLOT*2);
            interp_one();
            assert(ram16(PTR+2*SLOT)==cpu.a);
            return cpu.a;
        }
        interp_block();
    }
    fprintf(stderr,"name routine stalled, class %d at %02x:%04x\n",raw,cpu.pb,cpu.pc);
    abort();
}
static void selection(void) {
    // Keep existing ordinary identities. Remove fixed IDs so the native
    // duplicate check cannot reject an already-present story character.
    for(int k=1;k<ARMY_SIZE;k++)
        if(!names_allowed(k))place(k,0,0);
    for(int raw=1;raw<=125;raw++) {
        int name=assign(raw);
        if(raw<78) {
            assert(name>=word(0) && name<word(1650) && names_allowed(SLOT));
            assert(!custom(SLOT) && names_set(SLOT,"FRESH") && custom(SLOT));
        } else {
            assert(name==(raw<82?0x7a4:word(1650+raw-82)));
            assert(!names_allowed(SLOT) && !custom(SLOT));
            assert(!names_set(SLOT,"NO") && !rename_begin(SLOT));
            if(raw>=82) {
                g_wram[RAW+SLOT]=2; // even with an ordinary class
                assert(!names_allowed(SLOT) && !names_set(SLOT,"NO"));
            }
        }
    }
    puts("PASS original assignment routine, 77 ordinary classes editable, 4 Lord and 44 fixed identities locked including after class changes.");
}
static void reuse(const char *file) {
    assert(state_load(file));
    for(int i=0;i<1694;i++) {
        place(SLOT,1,word(i));
        assert(!!names_allowed(SLOT)==(i<1650));
    }
    assert(!names_allowed(0) && !names_allowed(-1) && !names_allowed(100));
    puts("PASS 1650 ordinary name records and all 44 fixed name records checked independently of the current class.");
    place(SLOT,1,word(0));
    assert(names_set(SLOT,"FIRST") && custom(SLOT));
    g_wram[RAW+SLOT]=3;names_frame(); // promotion
    assert(custom(SLOT));
    place(SLOT,0,word(0));names_frame();
    place(SLOT,1,word(0));assert(!custom(SLOT));
    assert(names_set(SLOT,"SECOND"));
    cpu.x=SLOT*2;
    HookFn hook=hook_find(HOOK_KEY(3,0xeea2,0,0));assert(hook);
    assert(!hook() && !custom(SLOT)); // same name re-rolled in the same frame
    assert(names_set(SLOT,"THIRD"));
    place(SLOT,106,word(1674));  // fixed identity replaces ordinary member
    assert(!custom(SLOT) && !names_allowed(SLOT));
    names_frame();
    place(SLOT,1,word(0));assert(!custom(SLOT));
    assert(names_set(SLOT,"FOURTH"));
    place(SLOT,2,word(1));names_frame();
    assert(!custom(SLOT) && names_set(SLOT,"NEW") && custom(SLOT));
    assert(state_save(getenv("NAMED_STATE")));
    place(SLOT,0,0); names_frame();
    assert(state_load(getenv("NAMED_STATE")) && custom(SLOT));
    place(SLOT,108,word(1676));
    assert(!custom(SLOT) && !names_set(SLOT,"NO"));
    assert(state_save(getenv("NAMED_STATE")));
    assert(state_load(getenv("NAMED_STATE")) && !custom(SLOT) && !names_allowed(SLOT));
    names_new_game();
    puts("PASS promotion, erasure, same-name reuse, later ordinary and story recruits, state round trips.");
}
int __wrap_headless_run(const Options *o) {
    assert(state_load(o->load_state));
    if(getenv("CHECK_ROSTER_ONLY")) {
        int fixed=0,generic=0;
        for(int i=0;i<ARMY_SIZE;i++){
            if(!ram8(RAW+i))continue;
            if(i==0 || ram8(RAW+i)>=78 || ram16(PTR+2*i)>=word(1650)){
                assert(!names_allowed(i) && !names_set(i,"NO") && !rename_begin(i));
                fixed++;
            } else {
                assert(names_allowed(i) && names_set(i,"TEMPNAME") && custom(i));
                generic++;
            }
        }
        printf("PASS existing roster in memory, %d editable, %d protected, no state written.\n",generic,fixed);
        return 0;
    }
    selection();
    reuse(o->load_state);
    return 0;
}
