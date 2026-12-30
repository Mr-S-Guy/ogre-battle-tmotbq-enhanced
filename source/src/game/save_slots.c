// "DATA SAVE" after a victory and "DATA LOAD" from Continue (bank 04).
// Three slot boxes, $07A2 = highlighted slot.
//
// Per frame 04:B905 checks the pad: A confirms the slot (04:B90B), B leaves (04:B92D), and
// up/down move the highlight, redrawn by 04:B981 (old slot in $00, new slot in $07A2).
// The slot boxes are part of the screen layout (34 pixels apart).
#include "cpu.h"
#include "guide_page.h"
#include "hooks.h"
#include "../ui/ui.h"
#include "wram.h"

#define POLL 0xB905     // A 16-bit, X/Y 16-bit at this point
#define LOAD 0xB90B
#define BACK 0xB92D
#define REDRAW 0xB981   // ends with RTS
#define RAM_SLOT 0x07A2
#define SLOTS 3

static int pending_slot = -1;
static unsigned pending_epoch;

static void highlight(int slot) {
    g_wram[cpu.d & 0xffff] = g_wram[RAM_SLOT]; // $00 = previous slot
    g_wram[RAM_SLOT] = slot;
    cpu.fm = 1; // (the skipped first instruction switches A to 8 bits)
    cpu.pc = REDRAW;
}

static int save_slots_poll(void) {
    int cur = g_wram[RAM_SLOT];
    if (pending_slot >= 0) {
        int k = pending_slot;
        pending_slot = -1;
        // A state load cancels input, including a slot click waiting for
        // the original highlight animation to finish.
        if (k == cur && pending_epoch == ui_map_epoch) {
            cpu.fm = 1; cpu.pc = LOAD; return 1;
        }
    }
    ui_begin_targets("save slots");
    // Match 04:B90F. Mode 2 accepts an empty slot for writing.
    guide_note(ram8(0xCA) == 2 ? GUIDE_SAVE : GUIDE_LOAD);
    for (int k = 0; k < SLOTS; k++) ui_add_target(40, 120 + 34 * k, 176, 22, k);

    UiClick button = UI_CLICK_NONE;
    int clicked = ui_take_click(&button);
    if (clicked != -2 && button == UI_CLICK_RIGHT) { cpu.fm = 1; cpu.pc = BACK; return 1; }
    if (clicked >= 0) {
        if (clicked == cur) { cpu.fm = 1; cpu.pc = LOAD; return 1; }
        pending_slot = clicked;
        pending_epoch = ui_map_epoch;
        highlight(clicked);
        return 1;
    }
    int hover = ui_hover_moved();
    if (hover >= 0 && hover != cur) { highlight(hover); return 1; }
    return 0;
}

void save_slots_install(void) {
    hook_register(HOOK_KEY(0x04, POLL, 0, 0), save_slots_poll, "save slot list");
}
