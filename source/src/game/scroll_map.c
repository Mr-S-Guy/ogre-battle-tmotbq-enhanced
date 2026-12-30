// World-map scroll ("The Zeteginea Age"): pick the next stage.
//
// The parchment map is run by bank 04. Its per-frame handler starts at 04:ABEF with 8-bit A and
// 16-bit X/Y. It reads the pad bytes: X ($A9 bit 6) opens the menu, A ($A9 bit 7) starts the
// stage under the cursor, and the d-pad moves the hand cursor. The cursor is object 0
// ($0441 = x, $04A1 = y, screen pixels, clamped by 04:AD27 to x 50..204, y 32..184). Each frame
// 04:B504 compares it with the 31 location objects (3..33): when it rests within 6 pixels, it
// stores the location's label frame in $0412 (0 = not on a location). 04:AC0A reads $0412 and
// starts that stage (stage = $0412 - 11).
//
// Mouse: pointer motion places the hand cursor under the pointer (the hot spot is 2 pixels left
// of and 4 above the object position, as for the game's own hit test). A left click does the
// same, lets the game run one frame (so 04:B504 refreshes $0412), and then enters the game's
// own "A pressed" code at 04:AC05; a click that is not on a location does nothing. A right click
// opens the scroll menu at 04:ABF5, like X. When the pointer is left or right of the cursor
// range, the game's own scroll request ($A7 bit 5 / 4, set by 04:ACBF / 04:ACD6 when the cursor
// hits the edge) is raised, which scrolls the map.
#include "cpu.h"
#include "guide_page.h"
#include "hooks.h"
#include "../ui/ui.h"
#include "wram.h"

#define SCROLL_FRAME 0xABEF
#define CONFIRM_ENTRY 0xAC05 // "A pressed": checks $07B5, reads $0412, starts the stage
#define MENU_ENTRY 0xABF5    // "X pressed": opens the scroll menu

#define RAM_SCROLL_CUR_X 0x0441
#define RAM_SCROLL_CUR_Y 0x04A1
#define RAM_SCROLL_LABEL 0x0412   // label frame of the location under the cursor, 0 = none
#define RAM_SCROLL_REQUEST 0x00A7 // scroll request bits: 0x20 left, 0x10 right
#define HOTSPOT_DX 2
#define HOTSPOT_DY 4
#define LIMIT_MIN_X 0x32
#define LIMIT_MAX_X 0xCC
#define LIMIT_MIN_Y 0x20
#define LIMIT_MAX_Y 0xB8
#define CLICK_WAIT_FRAMES 4

enum { CLICK_NONE, CLICK_CONFIRM, CLICK_MENU };
static int pending;
static uint32_t pending_since;
static unsigned pending_epoch;
static unsigned last_motion;
static unsigned pan_motion;
static int edge_suspended;

static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// In the unfolded view the pointer already uses the map's X coordinate.
// Fit it into the native cursor + even camera offset without changing
// the picture. The original code updates the objects, tests the location,
// draws the name and starts the stage. F8 can restore that same position.
static int unfolded(void) { return ui_world_active && ui_margin > 0; }

static void place_hand(int x, int y) {
    if (unfolded()) {
        int camera = (int16_t)ram16(0x80);
        int hand = x + HOTSPOT_DX;
        if (hand-camera < LIMIT_MIN_X) camera = (hand-LIMIT_MIN_X) & ~1;
        if (hand-camera > LIMIT_MAX_X) camera = (hand-LIMIT_MAX_X+1) & ~1;
        camera = clamp(camera,-48,44);
        ram8_set(0x80,(uint8_t)camera);
        ram8_set(0x81,(uint16_t)camera >> 8);
        x -= camera;
    }
    g_wram[RAM_SCROLL_CUR_X] = clamp(x + HOTSPOT_DX, LIMIT_MIN_X, LIMIT_MAX_X);
    g_wram[RAM_SCROLL_CUR_Y] = clamp(y + HOTSPOT_DY, LIMIT_MIN_Y, LIMIT_MAX_Y);
}

// pointer left or right of the cursor range: ask the game to scroll that way
static void request_scroll(int x) {
    if (unfolded()) return;
    if (x + HOTSPOT_DX < LIMIT_MIN_X) g_wram[RAM_SCROLL_REQUEST] |= 0x20;
    else if (x + HOTSPOT_DX > LIMIT_MAX_X) g_wram[RAM_SCROLL_REQUEST] |= 0x10;
}

static int scroll_frame(void) {
    guide_note(GUIDE_WORLD);
    if (unfolded()) ui_pointer_region(UI_POINTER_WORLD,0,24,247,162);
    else ui_pointer_region(UI_POINTER_WORLD,LIMIT_MIN_X-HOTSPOT_DX,LIMIT_MIN_Y-HOTSPOT_DY,
                           LIMIT_MAX_X-LIMIT_MIN_X+1,LIMIT_MAX_Y-LIMIT_MIN_Y+1);
    int x, y;
    UiClick button;
    // A restored map may already have a different stage highlighted.
    if (pending_epoch != ui_map_epoch) pending = CLICK_NONE;
    if (ui_motion_age() > 1) last_motion = ui_motion_serial(); // motion while another screen was up
    if (ui_peek_click(&x, &y, &button)) {
        ui_take_any_click(NULL);
        if (unfolded() && button != UI_CLICK_RIGHT &&
            ((unsigned)x > 246 || y < 24 || y > 185)) {
            pending = CLICK_NONE;
            return 0;
        }
        if (!unfolded() || button != UI_CLICK_RIGHT) place_hand(x,y);
        pending = button == UI_CLICK_RIGHT ? CLICK_MENU : CLICK_CONFIRM;
        pending_since = g_frame_count;
        pending_epoch = ui_map_epoch;
        last_motion = ui_motion_serial();
        return 0; // let the game run a frame: it refreshes $0412 for the new cursor position
    }
    if (pending == CLICK_MENU) {
        pending = CLICK_NONE;
        cpu.fm = 1;
        cpu.pc = MENU_ENTRY;
        return 1;
    }
    if (pending == CLICK_CONFIRM) {
        if (g_frame_count - pending_since < 2) return 0; // $0412 not refreshed yet
        // When a previously culled animated location first enters the
        // native window it can take an extra poll to acquire its frame.
        if (unfolded() && !ram8(RAM_SCROLL_LABEL) && g_frame_count-pending_since < CLICK_WAIT_FRAMES) return 0;
        pending = CLICK_NONE;
        if (g_wram[RAM_SCROLL_LABEL] == 0) return 0; // not on a location: nothing happens
        cpu.fm = 1;
        cpu.pc = CONFIRM_ENTRY;
        return 1;
    }
    // The original parchment only scrolls horizontally. In widescreen
    // the whole map is visible. Camera input never moves the hand.
    if (!ui_tick.extra && ui_pan_x && !unfolded()) {
        int dx=ui_pan_step(PAN_WORLD_X,1);
        if (dx) g_wram[RAM_SCROLL_REQUEST] |= dx<0 ? 0x20 : 0x10;
        pan_motion=ui_motion_serial();
        edge_suspended=1;
    }
    if (pan_motion!=ui_motion_serial()) edge_suspended=0;
    if (!ui_mouse_pos(&x, &y)) return 0; // no mouse: pad as usual
    if (ui_motion_serial() != last_motion && ui_motion_age() <= 1) {
        last_motion = ui_motion_serial();
        if (unfolded() && ((unsigned)x >= 256 || y < 24 || y >= 200)) return 0;
        place_hand(x, y);
        if (!ui_tick.extra && !edge_suspended) request_scroll(x);
    } else if (!ui_tick.extra && !edge_suspended && ui_motion_age() < 60 * 30) {
        request_scroll(x); // resting at the border keeps scrolling
    }
    return 0;
}

// A and X are checked before $AC71. Bypass just the hand velocity,
// acceleration and scroll step. Still clamp, refresh labels and hit-test.
static int hand_motion(void) {
    if (!ui_tick.extra) return 0;
    cpu.pc=0xAD19;
    return 1;
}

void scroll_map_install(void) {
    hook_register(HOOK_KEY(4, 0xAC71, 1, 0), hand_motion, "world-map hand pace");
    hook_register(HOOK_KEY(0x04, SCROLL_FRAME, 1, 0), scroll_frame, "world-map scroll: stage pick");
}
