#include "map_penalty.h"
#include "cpu.h"
#include "hooks.h"
#include "wram.h"

// The stage counts noons but has no history of changes to the Rep meter.
// Only the zero-floor exceptions need extra state. Bind them to the stage
// and its day count so that another map or visit cannot inherit them.
static struct {
    uint16_t day,skipped;
    uint8_t stage;
} ledger;

static int overdue(void) {
    unsigned id=ram8(0x15fc);
    if(id>=30 || !ram16(0x1655))return 0;
    return (int)ram16(0x1657)-(ram8(0x1723+id)?0:ram16(0x1655));
}

uint16_t map_penalty_skipped(void) {
    if(!ledger.skipped || ledger.stage!=ram8(0x15fc) || ledger.day!=ram16(0x1657) ||
       ledger.skipped>overdue())return 0;
    return ledger.skipped;
}

void map_penalty_restore(uint16_t skipped) {
    ledger.stage=ram8(0x15fc);
    ledger.day=ram16(0x1657);
    ledger.skipped=skipped<=overdue()?skipped:0;
}

static int observe_noon(void) {
    // Only 05:B342's JSR to 05:872F is the one-point daily debit.
    // Other gains and losses share the same routine. It runs after
    // the day increment and before $157C is changed. Never consume it.
    if(cpu.s>0x1ffd || ram16(cpu.s+1)!=0xb344 || (cpu.a&255)!=255)return 0;
    int late=overdue();
    if(late<=0)return 0;
    unsigned n=0;
    if(late>1 && ledger.stage==ram8(0x15fc) && ledger.day+1==ram16(0x1657))
        n=ledger.skipped;
    map_penalty_restore(n+(ram8(0x157c)==0));
    return 0;
}

void map_penalty_install(void) {
    map_penalty_restore(0);
    hook_register(HOOK_KEY(5,0x872f,1,0),observe_noon,"daily reputation accounting");
}
