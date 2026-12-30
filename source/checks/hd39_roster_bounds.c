// The copy cursor is a 16-bit address in an explicit SRAM bank. An
// end-exclusive cursor exactly at an edge belongs to the preceding slot.
#include <assert.h>
#include "platform/platform.h"
#include "core/stageov.c"
int __wrap_headless_run(const Options *o){
    unsigned checks=0;
    assert(o->no_sram && o->no_mods);
    cpu.d=0;
    for(unsigned at=0;at<=3;at+=3)
        for(unsigned bank=0x6f;bank<=0x71;bank++)
            for(unsigned cursor=0;cursor<=65535;cursor++) {
                int fallback=-1, expected=-1;
                if(bank==0x70 && cursor>2 && cursor<=8192) {
                    expected=cursor<=0x0aac?0:cursor<=0x1556?1:2;
                    fallback=(expected+1)%3;
                }
                g_wram[at]=cursor;g_wram[at+1]=cursor>>8;g_wram[at+2]=bank;
                assert(expected==transfer_slot(at,fallback));
                checks++;
            }
    printf("PASS %u native copy cursor checks. All 65536 addresses in banks 6F, 70 and 71, both Save and Continue.\n",checks);
    return 0;
}
