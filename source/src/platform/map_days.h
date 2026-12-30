// UI-only snapshot. The game clock and stage cannot advance during Esc.
// Retain just the reveal preference in hd-settings.ini, never the counts.
#pragma once
#include "game/map_penalty.h"
enum { DAY_X=4, DAY_Y=4, DAY_W=96, DAY_H=34, DAY_GAP=4 };
typedef struct {
    GuideImage image;
    int show,active,cleared,limit,elapsed,lost,at_floor,minutes_to_noon,hot,dirty;
} MapDays;

// The stage clock is a 24-hour clock, with one Rep check at noon.
// At 12:00 it can take several frames for the daily report to appear.
// The game first computes income (00:BB84) and then opens the report
// (05:B311). Both calls precede the day increment at 05:B318. A save
// can land in either call, so distinguish them from an already processed
// noon using the live return addresses, without maintaining a timer.
static int days_minutes_to_noon(void) {
    int hour=ram8(0x1571),minute=ram8(0x1572);
    if(hour>=24 || minute>=60)return -1;
    int left=(12-hour)*60-minute;
    if(left==0 && ram8(0x1573)==0 && ram16(0x1ffe)==0xac69 &&
       (ram16(0x1ffc)==0xbb7c ||
        (ram16(0x1ffb)==0xbb82 && ram16(0x1ff6)==0xb315)))return 0;
    return left>0?left:left+24*60;
}

static void days_read(MapDays *d,int context) {
    d->active=d->hot=d->limit=d->elapsed=d->cleared=0;
    d->lost=d->at_floor=0;
    d->minutes_to_noon=-1;
    d->dirty=1;
    int id=ram8(0x15fc),page=context&GUIDE_PAGE_MASK;
    if(id>=30 || !ram16(0x1655) || ram8(0x1603)>18 || guide_opening ||
       ui_world_active || game_in_ending() || (context&GUIDE_ENDING) ||
       page==GUIDE_TITLE_NEW || page==GUIDE_TITLE_BOTH || page==GUIDE_INTRO ||
       page==GUIDE_SPLASH || page==GUIDE_WORLD || page==GUIDE_WORLD_MENU ||
       page==GUIDE_RESULTS || page==GUIDE_NEW_NAME || page==GUIDE_NAME_OK)return;

    // $1655 and mode 04/01 both survive the return to the world map.
    // The stage dispatcher's return address is in 00:ACxx, including a
    // nested fight, message or unit screen. A long call stacks bank 00
    // above the return PC. The world dispatcher returns to 00:AB5A.
    if(ram8(0x1fff)!=0xac && !(ram8(0x1fff)==0 && ram8(0x1ffe)==0xac))return;
    // Exclude defeat (Lord or HQ) and the 05:9087 -> 05:9E4A victory
    // sequence, which still has the encounter's mode and caller.
    if((ram8(0x8fa)&1) || ram8(0x1c4d) ||
       (ram16(0x1ff2)==0x9e53 && ram16(0x1ff4)==0x9089))return;

    // 05:B318 increments first, then 05:B331 tests elapsed > limit.
    // On revisits the cleared flag makes the first noon chargeable.
    d->active=1;
    d->cleared=ram8(0x1723+id)!=0;
    d->limit=d->cleared?0:ram16(0x1655);
    d->elapsed=ram16(0x1657);
    if(d->elapsed>d->limit)d->lost=d->elapsed-d->limit-map_penalty_skipped();
    d->at_floor=ram8(0x157c)==0;
    d->minutes_to_noon=days_minutes_to_noon();
}
