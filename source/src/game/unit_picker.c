// Unit picker (bank 02): after a command such as VIEW STATUS on the Edit Units screen, the game
// asks which unit to act on. The units' panels are entries in the widget table (see wram.h)
// with kind $F0, and the loop at 02:AEE1 moves the focus with the d-pad (02:AFD3 and friends),
// confirms with A (02:AF79) and backs out with B (02:AF67).
//
// Here each panel becomes a clickable area:
//   * hovering a panel focuses it the way a d-pad move does (store the focus, re-enter the loop);
//   * clicking a panel focuses and confirms it;
//   * right click backs out.
//
// The pad and wheel move the three-column window along the roster (down = further right).
// In the original layout the edge strips also scroll. In widescreen the visible neighbors
// instead have direct, stationary click targets. The stock comes after the units.
#include "cpu.h"
#include "guide_page.h"
#include "hooks.h"
#include "../ui/ui.h"
#include "roster.h"
#include <string.h>

#define PICK_LOOP 0xAEE1     // loop top: redraws the cursor for the focused widget
#define PICK_INPUT 0xAF09    // block that reads the pad (A 8-bit, X/Y 16-bit)
#define PICK_CONFIRM 0xAF79  // A pressed: act on the focused widget
#define PICK_CANCEL 0xAF67   // B pressed: back out
#define PICK_LEFT 0xB08D     // LEFT pressed: scrolls when the focus is in the left column
#define PICK_RIGHT 0xB16F    // RIGHT pressed: scrolls when the focus is in the right column
#define KIND_LEFT 0xF0       // panel kind of the left column
#define KIND_RIGHT 0xF1      // panel kind of the right column
#define ID_SCROLL_LEFT 0x100  // target ids above the widget numbers
#define ID_SCROLL_RIGHT 0x101
#define ID_SIDE 0x200         // plus the absolute slot, not the unit id
#define KIND_PANEL 0xF0      // panel widgets are kinds $F0 and up (the ADD CHARACTER picker numbers the
                             // panels of the 2nd and 3rd columns $FF and $F1)

// Height of a stock page panel: 14 pixels of frame and 16 per row of two characters (a full page
// of 11 rows reaches the bottom of the screen). Pages are numbered by the panel's item, $F0 + n.
static int stock_page_height(int page) {
    int n = 0;
    while (n < 0x100 && ram8(RAM_STOCK + n) != 0xff) n++;
    int count = n - page * STOCK_PAGE_SIZE;
    if (count > STOCK_PAGE_SIZE) count = STOCK_PAGE_SIZE;
    if (count < 1) count = 1;
    return 14 + 16 * ((count + 1) / 2);
}

// The first shown panel of a column, or -1 (then the picker has no such column).
static int column_panel(int kind) {
    int end = ram16(RAM_WIDGET_END);
    for (int i = ram16(RAM_WIDGET_FIRST); i < end && i < WIDGET_SLOTS; i++)
        if (ram8(RAM_WIDGET_KIND + i) == kind && ram8(RAM_WIDGET_X + i) != 0xff) return i;
    return -1;
}

// The widget position is the cursor spot near a panel's top-left corner; the panel itself is
// 78 pixels wide and 62 high around it (a stock page: as high as its rows). Other widgets are
// icon-sized. A character list of the stock also numbers its widgets $FF, so panels exist only
// where there is a left column.
static void widget_rect(int i, int panels, int *x, int *y, int *w, int *h) {
    int wx = ram8(RAM_WIDGET_X + i), wy = ram8(RAM_WIDGET_Y + i);
    if (panels && ram8(RAM_WIDGET_KIND + i) >= KIND_PANEL) {
        int item = ram8(RAM_PANEL_ITEM + ram8(RAM_PANEL_BASE) + i);
        *x = wx - 13; *y = wy - 4; *w = 78;
        *h = item >= 0xf0 && item < 0xfd ? stock_page_height(item - 0xf0) : 62;
    } else {
        *x = wx; *y = wy + 2; *w = 16; *h = 16;
    }
}

static int after_focus = -1;     // widget the pending action wants focused
static uint16_t after_focus_pc;  // PICK_CONFIRM or a scroll handler
static unsigned focus_epoch;

static void set_focus(int i) {
    g_wram[RAM_WIDGET_FOCUS] = i & 0xff;
    g_wram[RAM_WIDGET_FOCUS + 1] = i >> 8;
}

// Only the three-by-three roster can turn pages this way. A stock
// character grid and an editor popup can also use the picker loop.
static int wide_grid(void) {
    return ui_editor_active && ui_margin >= ROSTER_EDGE &&
           !ram16(RAM_WIDGET_FIRST) && ram16(RAM_WIDGET_END) == ROSTER_NEXT &&
           ram8(RAM_WIDGET_KIND) == KIND_LEFT && ram8(RAM_WIDGET_KIND+6) == KIND_RIGHT &&
           ram8(RAM_WIDGET_X) == 21 && ram8(RAM_WIDGET_X+6) == 181 &&
           ram8(RAM_WIDGET_Y) == 34 && ram8(RAM_WIDGET_Y+6) == 34 &&
           (ram16(0x7c) & 511) == ram8(0x340)*8;
}

static void side_targets(int slot, int x) {
    for (int r = 0; r < ROSTER_ROWS; ++r) {
        int item = roster_item(slot+r);
        if (item >= 0xfd) continue; // spacer, end marker or empty position
        int h = item >= 0xf0 ? stock_page_height(item-0xf0) : 62;
        ui_add_editor_side((UiTarget){x,30+64*r,78,h,ID_SIDE+slot+r});
    }
}

// The nine native widgets describe the three middle columns. On an
// outer click keep that window intact, and address the chosen panel by
// its absolute slot when the editor resolves its command. Never index
// the game's nine-entry coordinate tables with an outer column.
typedef struct {
    uint8_t active, base, slot, item, command;
} SidePick;
static SidePick pick;

static int valid_pick(void) {
    if (!pick.active) return 0;
    int offset = (int)pick.slot - pick.base;
    if (!((offset >= -ROSTER_ROWS && offset < 0) ||
          (offset >= ROSTER_NEXT && offset < ROSTER_NEXT+ROSTER_ROWS)) ||
        ram8(RAM_PANEL_BASE) != pick.base || ram8(0x04e2) != pick.command ||
        pick.item >= 0xfd || roster_item(pick.slot) != pick.item) {
        pick.active = 0;
        return 0;
    }
    return 1;
}

// The normal confirm first removes the highlight from the real widget.
// AD88 previously tested deployment for that widget. Supply the same
// flag for the clicked unit so the original command can accept or refuse it.
static int side_confirm(int slot) {
    int item = roster_item(slot);
    if (item >= 0xfd || !wide_grid()) return 0;
    pick = (SidePick){1,ram8(RAM_PANEL_BASE),slot,item,ram8(0x04e2)};
    if (!valid_pick()) return 0;
    ram8_set(0x1786,item < 0xf0 && ram8(0x1637+item) != 0xff);
    ui_clear_editor_sides();
    cpu.pc = PICK_CONFIRM;
    return 1;
}

// Each listed block starts with TDC, CLC, LDA, ADC, TAX and then
// LDA $0350,X. Only substitute the index. The original handler reads
// the actual entry, applies its restrictions and performs the edit.
static int side_index(void) {
    if (!valid_pick()) return 0;
    // A stock page has no unit header or leader to validate.
    if (cpu.pb == 9 && pick.item >= 0xf0) return 0;
    int done = cpu.pb == 2 &&
               (cpu.pc == 0xa34c || cpu.pc == 0xb63d || cpu.pc == 0xb6b8);
    cpu.a = cpu.x = pick.slot;
    cpu.fc = cpu.fv = 0;
    NZ16(cpu.x);
    cpu.pc += 9;
    // Formation consumes the unit directly. Other commands need the
    // same index again while constructing the unit or stock member list.
    if (done) pick.active = 0;
    return 1;
}

static int side_detail(void) {
    // At this point the game has saved the roster position and read the
    // correct item. The isolated unit card has its own layout. Slot zero
    // is already at its destination, so BA1C has no pan to perform.
    if (valid_pick() && (uint8_t)cpu.a == pick.item) set_focus(0);
    return 0;
}

static int end_pick(void) {
    pick.active = 0;
    return 0;
}

// A quicksave can land between the click and the last panel lookup.
// Preserve that committed selection only, never queued mouse input.
static const uint8_t pick_tag[] = {'H','D','1','2','P','I','C','K'};
size_t roster_pick_bytes(const uint8_t *data,size_t n) {
    size_t bytes=sizeof pick_tag + sizeof pick;
    return n>=bytes && !memcmp(data,pick_tag,sizeof pick_tag) ? bytes : 0;
}
void roster_pick_state(StateIO *s) {
    if (s->save) {
        if (valid_pick()) { sio(s,(void *)pick_tag,sizeof pick_tag); SIO(s,pick); }
    } else {
        pick.active = 0;
        after_focus = -1;
        if (!roster_pick_bytes(s->buf+s->pos,s->cap-s->pos)) return;
        s->pos += sizeof pick_tag;
        SIO(s,pick);
        valid_pick();
    }
}

static int unit_picker_poll(void) {
    pick.active = 0;
    int first = ram16(RAM_WIDGET_FIRST), end = ram16(RAM_WIDGET_END);
    int focus = ram16(RAM_WIDGET_FOCUS);
    if (end > WIDGET_SLOTS) end = WIDGET_SLOTS;

    if (after_focus >= 0) {
        int i = after_focus;
        after_focus = -1;
        if (i == focus && focus_epoch == ui_map_epoch) { cpu.pc = after_focus_pc; return 1; }
    }

    int left = column_panel(KIND_LEFT), right = column_panel(KIND_RIGHT);
    int base = ram8(RAM_PANEL_BASE);
    int can_left = left >= 0 && right >= 0 && base != 0;
    int can_right = right >= 0 && roster_item(base + ROSTER_NEXT) != 0xfe;

    ui_begin_targets("unit picker");
    guide_note(guide_with(GUIDE_PICKER,ram8(0x4e2)));
    for (int i = first; i < end; i++) {
        if (ram8(RAM_WIDGET_Y + i) == 0xff || ram8(RAM_WIDGET_X + i) == 0xff) continue;
        int x, y, w, h;
        widget_rect(i, left >= 0, &x, &y, &w, &h);
        ui_add_target(x, y, w, h, i);
    }

    if (wide_grid()) {
        if (can_left) side_targets(base-ROSTER_ROWS,-ROSTER_MARGIN);
        if (can_right) side_targets(base+ROSTER_NEXT,256-ROSTER_EDGE);
    } else {
        if (can_left) ui_add_target(0, 0, ROSTER_EDGE, 224, ID_SCROLL_LEFT);
        if (can_right) ui_add_target(256 - ROSTER_EDGE, 0, ROSTER_EDGE, 224, ID_SCROLL_RIGHT);
    }

    UiClick button = UI_CLICK_NONE;
    int clicked = ui_take_click(&button);
    if (clicked != -2 && button == UI_CLICK_RIGHT) {
        ui_clear_editor_sides();
        cpu.pc = PICK_CANCEL;
        return 1;
    }
    int wheel = ui_take_wheel();
    if (clicked >= ID_SIDE) return side_confirm(clicked-ID_SIDE);

    // an action that needs another widget focused shows the move first and runs on the next pass
    int target = -1;
    if (can_left && (wheel > 0 || clicked == ID_SCROLL_LEFT)) {
        target = left;
        after_focus_pc = PICK_LEFT;
    } else if (can_right && (wheel < 0 || clicked == ID_SCROLL_RIGHT)) {
        target = right;
        after_focus_pc = PICK_RIGHT;
    } else if (clicked >= 0 && clicked < WIDGET_SLOTS) {
        target = clicked;
        after_focus_pc = PICK_CONFIRM;
    }
    if (target >= 0) {
        ui_clear_editor_sides();
        if (target == focus) { cpu.pc = after_focus_pc; return 1; }
        after_focus = target;
        focus_epoch = ui_map_epoch;
    } else {
        target = ui_hover_moved();
        if (target >= WIDGET_SLOTS) target = -1;
    }
    if (target >= 0 && target != focus) {
        set_focus(target);
        cpu.pc = PICK_LOOP;
        return 1;
    }
    return 0; // keyboard / pad as usual
}

void unit_picker_install(void) {
    static const uint16_t lookups[] = {
        0xa383, 0xa401, 0x9c0f, 0xa34c,  // status, add, remove, formation
        0x9e15, 0x98a6, 0xa205,         // erase, class, leader
        0xa0c2, 0xa0f3,                 // item checks and target
        0xbf22, 0xc358,                 // secondary stock pickers
        0xad88, 0xb63d, 0xb6b8          // unit palette and unit/stock lists
    };
    for (unsigned i=0; i<sizeof(lookups)/sizeof(*lookups); ++i)
        hook_register(HOOK_KEY(2,lookups[i],1,0),side_index,"editor panel lookup");
    hook_register(HOOK_KEY(9,0x8f9d,1,0),side_index,"editor unit header");
    hook_register(HOOK_KEY(9,0x9470,1,0),side_index,"editor leader eligibility");
    hook_register(HOOK_KEY(2,0xb458,1,0),side_detail,"editor unit detail");
    hook_register(HOOK_KEY(2,0xb568,1,0),side_detail,"editor stock detail");
    hook_register(HOOK_KEY(2,0x973b,1,0),end_pick,"editor roster entry");
    hook_register(HOOK_KEY(2,0x97d1,1,0),end_pick,"editor stock entry");
    hook_register(HOOK_KEY(2,0x9607,1,0),end_pick,"editor command bar");
    hook_register(HOOK_KEY(2,0x9556,1,0),end_pick,"editor selection refused");
    hook_register(HOOK_KEY(0x02, PICK_INPUT, 1, 0), unit_picker_poll, "unit picker (edit units)");
}
