// Options: five settings rows, shown in two places that share the same settings:
//   * the OPTIONS screen of the world map's scroll menu (bank 04), and
//   * the options panel of the stage map's X menu (bank 06), further down in this file.
//
// World map version:
//
// 04:AE41 runs every frame. $CC is the highlighted row; up/down change it and 04:AE8B redraws
// the row highlight and all values (it falls through to 04:AF08). Left/right call the row's
// handler (jump table at 04:AED7), which flips or steps that row's setting. B leaves (04:AE47).
//
// Rows 0-2 are ON/OFF switches (0 = ON); rows 3-4 have three levels (0..2). Clicking a value box
// stores that value and redraws; hovering a row highlights it. Box positions are screen art.
#include "cpu.h"
#include "guide_page.h"
#include "hooks.h"
#include "../ui/ui.h"

#define POLL 0xAE41        // A 16-bit here; the original switches it to 8 bits first
#define BACK 0xAE47
#define REDRAW_ALL 0xAE8B  // row highlight + values
#define DP_ROW 0xCC
#define ROWS 5

typedef struct {
    uint16_t setting;   // WRAM byte holding the value
    uint8_t values;     // 2 = ON/OFF, 3 = levels
} OptionRow;

static const OptionRow ROW[ROWS] = {
    {0x165D, 2}, {0x1659, 2}, {0x165A, 2}, {0x165B, 3}, {0x165C, 3},
};

// Both panels use the same button grid, with a different top and left margin.
static int box_x(int values, int v) { return (values == 2 ? 128 : 120) + 16 * v; }
#define BOX_W 16
#define ROW_H 16
#define ROW_PITCH 24

static void option_targets(int left, int top) {
    // Value buttons have priority over the hover region for the whole row.
    for (int r = 0; r < ROWS; r++)
        for (int v = 0; v < ROW[r].values; v++)
            ui_add_target(box_x(ROW[r].values, v), top + r * ROW_PITCH,
                          BOX_W, ROW_H, 100 + 10 * r + v);
    for (int r = 0; r < ROWS; r++)
        ui_add_target(left, top + r * ROW_PITCH, 176 - left, ROW_H, r);
}

static void set_row(int r) { g_wram[(cpu.d + DP_ROW) & 0xffff] = r; }

static void store(int r, int v) {
    g_wram[ROW[r].setting] = v;
    if (ROW[r].setting == 0x1659) g_wram[(cpu.d + 0xD4) & 0xffff] = v == 0 ? 1 : 0xFF; // as 04:AEF5 does
}

static void redraw(void) {
    cpu.fm = 1;
    cpu.pc = REDRAW_ALL;
}

static int options_poll(void) {
    ui_begin_targets("options");
    guide_note(GUIDE_OPTION);
    option_targets(88, 56);

    UiClick button = UI_CLICK_NONE;
    int clicked = ui_take_click(&button);
    if (clicked != -2 && button == UI_CLICK_RIGHT) { cpu.fm = 1; cpu.pc = BACK; return 1; }
    if (clicked >= 100) {
        int r = (clicked - 100) / 10, v = (clicked - 100) % 10;
        set_row(r);
        store(r, v);
        redraw();
        return 1;
    }
    int hover = ui_hover_moved();
    if (hover >= 100) hover = (hover - 100) / 10;
    if (hover >= 0 && hover != g_wram[(cpu.d + DP_ROW) & 0xffff]) {
        set_row(hover);
        redraw();
        return 1;
    }
    return 0;
}

// ------------------------------------------------------------------ stage-map options panel
// 06:BBF7 runs every frame inside a subroutine: $0474 is the highlighted row; up/down change it
// and loop back to 06:BBC4 (which redraws). Left/right leave the subroutine through 06:BC82 /
// 06:BC8B, returning -1 / +1 for the caller to apply to the row's setting; B leaves via 06:BC34.
#define MAP_POLL 0xBBF7
#define MAP_REDRAW 0xBBC4
#define MAP_STEP_DOWN 0xBC82 // returns -1
#define MAP_STEP_UP 0xBC8B   // returns +1
#define MAP_BACK 0xBC34
#define MAP_ROW 0x0474

static int map_target_row = -1, map_target_value;
static unsigned map_target_epoch;

static int map_options_poll(void) {
    ui_begin_targets("map options");
    guide_note(GUIDE_MAP_OPTION);
    option_targets(76, 16);

    int row = g_wram[MAP_ROW];
    UiClick button = UI_CLICK_NONE;
    int clicked = ui_take_click(&button);
    // A value click may need a row redraw before the first native step.
    // Do not finish that old click after loading or leaving Options.
    if (map_target_epoch != ui_map_epoch) map_target_row = -1;
    if (clicked != -2 && button == UI_CLICK_RIGHT) {
        map_target_row = -1;
        cpu.pc = MAP_BACK;
        return 1;
    }
    if (clicked >= 100) {
        map_target_row = (clicked - 100) / 10;
        map_target_value = (clicked - 100) % 10;
        map_target_epoch = ui_map_epoch;
    }

    if (map_target_row >= 0) {
        if (row != map_target_row) { g_wram[MAP_ROW] = map_target_row; cpu.pc = MAP_REDRAW; return 1; }
        int cur = g_wram[ROW[row].setting];
        if (cur == map_target_value) { map_target_row = -1; return 0; }
        // one step toward the clicked value per frame, through the game's own handlers
        cpu.pc = map_target_value > cur ? MAP_STEP_UP : MAP_STEP_DOWN;
        return 1;
    }
    int hover = ui_hover_moved();
    if (hover >= 100) hover = (hover - 100) / 10;
    if (hover >= 0 && hover != row) { g_wram[MAP_ROW] = hover; cpu.pc = MAP_REDRAW; return 1; }
    return 0;
}

void options_screen_install(void) {
    hook_register(HOOK_KEY(0x06, MAP_POLL, 1, 0), map_options_poll, "map options panel");
    hook_register(HOOK_KEY(0x04, POLL, 0, 0), options_poll, "options screen");
}
