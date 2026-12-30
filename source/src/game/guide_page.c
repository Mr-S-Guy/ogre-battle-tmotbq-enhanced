// HD25. Describe the input that owns the current frame. No input, game
// memory, timing, or save data is modified by the guide.
#include "guide_page.h"
#include "names.h"
#include "name_session.h"
#include "cpu.h"
#include "wram.h"
#include "ui/ui.h"

enum { COMMAND=0x04e2, MENU=0x0420, MODE=0xca, SCREEN=0xcb, STEP=0xcc };

void guide_map(int browse) {
    // A flag is only valid in the Move loop. Other target selectors
    // (deploy, equip, etc.) share the engine's map cursor.
    if (browse) guide_note(GUIDE_PLAY);
    else guide_note(ram8(COMMAND)==0 ? GUIDE_TARGET : GUIDE_AIM_UNIT);
}

void guide_widget(void) {
    int i=ram16(RAM_WIDGET_FOCUS), n=ram16(RAM_WIDGET_END);
    if (i>=n || n>WIDGET_SLOTS) { guide_note(GUIDE_CHOOSE); return; }
    unsigned option=ram8(RAM_WIDGET_KIND+i), menu=ram8(MENU);
    unsigned command=ram8(COMMAND);
    if (menu==0x18 && n==8) {
        guide_note(guide_with(GUIDE_EDITOR,option)); return;
    }
    if (menu==0x16 && n==6) {
        guide_note(guide_with(ram8(RAM_WIDGET_KIND)==33?GUIDE_ITEM_MENU:GUIDE_MAP_MENU,option)); return;
    }
    if (menu==2 && option==0x7f) { guide_note(GUIDE_UNIT_TOWN); return; }
    if ((menu==0x12 || menu==0x13 || menu==0x14) &&
        ram8(0x1238)==10 && ram8(0x1239)==4 && ram8(RAM_WIDGET_KIND+n-1)==0x80) {
        int page=option==0x80 ? GUIDE_HEADER : option==0xff ? GUIDE_MEMBER :
                 menu==0x13 ? GUIDE_COMMAND : guide_with(GUIDE_SUBCOMMAND,option);
        guide_note(page);
        return;
    }
    if (ui_editor_active) {
        int page=GUIDE_ROSTER;
        switch(command) {
        case 15: page=GUIDE_EDIT; break;
        case 31: page=GUIDE_REMOVE; break;
        case 10: page=GUIDE_LEADER; break;
        case 8:  page=GUIDE_ERASE; break;
        case 6:  page=menu==4 && n==10 ? GUIDE_PLACE : GUIDE_ADD; break;
        case 7:  page=n==10 ? GUIDE_PLACE : GUIDE_FORMATION; break;
        case 32: page=GUIDE_CLASS; break;
        }
        guide_note(page);
    } else guide_note(GUIDE_CHOOSE);
}

static int shop_action(void) {
    int cmd=ram8(COMMAND);
    return ram8(MODE)==4 && ram8(SCREEN)==1 && ram8(STEP)==16 &&
           (cmd==14 || cmd==35) ? cmd : 0;
}

void guide_message(void) { guide_note(guide_with(GUIDE_MESSAGE,shop_action())); }

void guide_choice(void) {
    int count=ram8(RAM_CHOICE_COUNT), flags=ram8(RAM_CHOICE_FLAGS);
    int kind=ram8(RAM_TEXT_WINDOW_KIND), cmd=ram8(COMMAND);
    int horizontal=count>1 && ram8(RAM_CHOICE_TABLE)==ram8(RAM_CHOICE_TABLE+2);
    int extra=(flags&0x40?GUIDE_HELP:0) | (flags&0x80?GUIDE_PAGED:0);
    if (ram8(MODE)==3 && kind==7) {
        if (ram8(SCREEN)==2 && ram8(STEP)==2) { guide_note(GUIDE_NAME_OK); return; }
        if (ram8(SCREEN)==3 && ram8(STEP)==1) { guide_note(GUIDE_SEX); return; }
        if (ram8(SCREEN)==3 && ram8(STEP)==5) { guide_note(GUIDE_QUESTION); return; }
    }
    if (ram8(MODE)==7 && kind==2) {
        if (ram8(SCREEN)==6) { guide_note(GUIDE_DECK); return; }
        if (ram8(SCREEN)==7) { guide_note(GUIDE_PLAN); return; }
    }
    if (kind==6) {
        // The L-button list is opened directly by bank 09 (09:AAD6).
        // It retains the previous icon's command ID, even after Deploy.
        uint16_t s=cpu.s;
        if (ram8((uint16_t)(s+25))==9 && ram16((uint16_t)(s+26))==0xaad6) {
            guide_note(GUIDE_DEPLOYED); return;
        }
        if (cmd==9 && !(flags&0xc0)) { guide_note(GUIDE_DEPLOY); return; }
        if (cmd==32 && ui_editor_active) { guide_note(GUIDE_CLASSES); return; }
        if (cmd==3) { guide_note(GUIDE_MAP_CARDS|extra); return; }
        if (cmd==2) { guide_note(GUIDE_TACTICS|extra); return; }
    }
    if ((kind==6 || kind==7) && (flags&0xc0)) {
        if (cmd==14) { guide_note(GUIDE_SHOP|extra); return; }
        if (cmd>=33 && cmd<=37) { guide_note(guide_with(GUIDE_ITEMS|extra,cmd)); return; }
    }
    if (count==2 && horizontal && kind==7) {
        int review=ui_editor_active && (cmd==8 || cmd==31 || cmd==6 || cmd==7 || cmd==32);
        guide_note(review?guide_with(GUIDE_REVIEW,cmd):guide_with(GUIDE_YESNO,shop_action()));
    } else guide_note(GUIDE_LIST|extra|(horizontal?GUIDE_HORIZONTAL:0));
}

// Both routes keep the previous encounter mode through the closing story,
// credits and final card. The corresponding victory bit is already stored in
// every save at that point, including a reload half way through the credits.
int game_in_ending(void) {
    return (ram8(MODE)==7 || ram8(MODE)==12) &&
           (ram8(0x1723+24)==1 || ram8(0x1723+29)==1);
}

int guide_page(int focused_id) {
    if (rename_active()) return GUIDE_RENAME | (ram8(0x442)?0:GUIDE_EMPTY);
    if (name_screen()) return GUIDE_NEW_NAME | (ram8(0x442)?0:GUIDE_EMPTY);
    if (ui_destination_active()) return ram8(RAM_MAP_BUSY)?GUIDE_CAMERA:GUIDE_VIEW;
    int key=guide_live, page=key&GUIDE_PAGE_MASK;
    // The native 00:ACB0 and 00:AD86 loops reject selection at this scale.
    if ((page==GUIDE_PLAY || page==GUIDE_TARGET) && ram16(0x14bb)>=0x180)
        key|=GUIDE_OVERVIEW;
    if (page==GUIDE_PLAY) return key|(ram8(0x14eb)?GUIDE_CLOCK:0);
    if (page==GUIDE_WORLD && ui_world_active && ui_margin>0) return key|GUIDE_UNFOLDED;
    if ((page==GUIDE_WAIT || page==GUIDE_COMBAT) && game_in_ending())
        return GUIDE_WAIT|GUIDE_ENDING;
    if (page==GUIDE_WAIT && ram8(MODE)==7) return GUIDE_COMBAT;
    if (page==GUIDE_WAIT && guide_opening) return GUIDE_INTRO;
    if (page==GUIDE_BAR && ram8(RAM_BATTLE_CMD_SEL)<BATTLE_CMD_SLOTS)
        return guide_with(page,ram8(RAM_BATTLE_CMD_SEL));
    // Renaming must follow the same ID, roster and rendered-text checks
    // as the badge. Recognizing an extra menu never grants edit access.
    switch (page) {
    case GUIDE_EDIT: case GUIDE_DETAIL: case GUIDE_COMMAND: case GUIDE_MEMBER:
    case GUIDE_HEADER: case GUIDE_SUBCOMMAND: case GUIDE_REMOVE: case GUIDE_ERASE:
    case GUIDE_LEADER: case GUIDE_ROSTER: {
        NameCard c;
        int has=names_inspect(&c);
        if (has && c.id>=0 && c.id==focused_id) return GUIDE_FOCUS;
        if (has) return key|(c.id<0 ? GUIDE_FIXED : c.up ? GUIDE_UP : 0);
        if (!ui_editor_active && ram8(RAM_UNIT_WINDOW_ENEMY)) return key|GUIDE_FIXED;
        return key|GUIDE_ALT;
    }
    default: return key;
    }
}
