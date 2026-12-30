// A page plus small, display-only flags forms the controller texture cache key.
#pragma once
typedef enum {
    GUIDE_PLAY, GUIDE_TITLE_NEW, GUIDE_TITLE_BOTH, // title choice count
    GUIDE_EDIT, GUIDE_DETAIL, GUIDE_COMMAND, GUIDE_MEMBER, GUIDE_HEADER,
    GUIDE_FOCUS, GUIDE_ENEMY, GUIDE_NEW_NAME, GUIDE_NAME_OK, GUIDE_RENAME,
    GUIDE_WAIT, GUIDE_SKIP, GUIDE_INTRO, GUIDE_WORLD, GUIDE_WORLD_MENU,
    GUIDE_SAVE_MENU, GUIDE_SAVE, GUIDE_LOAD, GUIDE_OPTION, GUIDE_MAP_OPTION,
    GUIDE_SEX, GUIDE_QUESTION, GUIDE_FAN, GUIDE_EDITOR, GUIDE_PICKER,
    GUIDE_REMOVE, GUIDE_LEADER, GUIDE_ERASE, GUIDE_ADD, GUIDE_FORMATION,
    GUIDE_PLACE, GUIDE_CLASS, GUIDE_CLASSES, GUIDE_REVIEW, GUIDE_ROSTER,
    GUIDE_MAP_MENU, GUIDE_UNIT_TOWN, GUIDE_CHOOSE, GUIDE_SUBCOMMAND,
    GUIDE_TARGET, GUIDE_AIM_UNIT, GUIDE_VIEW, GUIDE_CAMERA, GUIDE_DEPLOY,
    GUIDE_DEPLOYED, GUIDE_COMBAT, GUIDE_OPEN_BAR, GUIDE_BAR, GUIDE_DECK,
    GUIDE_PLAN, GUIDE_TAROT, GUIDE_MAP_CARDS, GUIDE_TACTICS, GUIDE_SHOP,
    GUIDE_ITEM_MENU, GUIDE_ITEMS, GUIDE_AMOUNT, GUIDE_LIST, GUIDE_YESNO,
    GUIDE_NEXT, GUIDE_CLOSE, GUIDE_MESSAGE, GUIDE_TERRAIN, GUIDE_MUSIC,
    GUIDE_RESULTS, GUIDE_SPLASH, GUIDE_PAGE_COUNT
} GuidePage;
enum {
    GUIDE_PAGE_MASK=0xff,
    GUIDE_FIXED=1<<8, GUIDE_ALT=1<<9, GUIDE_UP=1<<10, GUIDE_EMPTY=1<<11,
    GUIDE_PAUSED=1<<12, GUIDE_CLOCK=1<<13, GUIDE_HELP=1<<14,
    GUIDE_PAGED=1<<15, GUIDE_HORIZONTAL=1<<16, GUIDE_ARG_SHIFT=17,
    GUIDE_UNFOLDED=1<<25, GUIDE_OVERVIEW=1<<26, GUIDE_ENDING=1<<27
};
static inline int guide_arg(int key) { return (key >> GUIDE_ARG_SHIFT)&255; }
static inline int guide_with(int page,int arg) { return page | ((arg&255)<<GUIDE_ARG_SHIFT); }

// Polling routines publish input ownership. It expires in emulated time,
// stays put while paused, and is discarded on a load or screen switch.
int game_in_ending(void);
void guide_note(int context);
extern int guide_live, guide_opening;
void guide_widget(void);
void guide_choice(void);
void guide_message(void);
void guide_map(int browse);
int guide_page(int focused_id);
