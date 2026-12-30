// World map: the cursor follows the mouse, and clicks are answered as map commands.
//
//  * 00:B1E0 "move map cursor": once per frame the game moves its cursor by the held d-pad
//    directions (with acceleration) at $14DE/$14E0. When the mouse moves, the cursor is placed
//    under the pointer instead. Everything that depends on the cursor (unit under the cursor,
//    edge scrolling, map coordinates) is then computed by the game as usual.
//
//    With the pointer at an edge of the picture the cursor is pushed toward that edge,
//    which makes the game scroll the map (edge scrolling).
//
//  * 00:AF87 "read map command": the game asks which command the player gave this frame:
//    0 none, 1 confirm (A), 2 cancel (B), 3 menu (X), 4 Start, 5 Select. A left click answers
//    "confirm at the clicked spot", a right click answers "cancel". While the player is just
//    browsing the map, B does nothing (its handler, via 00:ACEB, only runs in a debug build:
//    ROM byte 00:FFF0), so there a right click answers "menu" and opens the map menu like X.
#include "cpu.h"
#include "guide_page.h"
#include "hooks.h"
#include "../ui/ui.h"
#include "wram.h"

#define MOVE_CURSOR 0xB1E0
#define EDGE_SCROLL 0xB590       // "cursor at an edge + direction held -> scroll the camera"
#define EDGE_SCROLL_APPLY 0xB5EC // scrolls by (X, Y) and marks the map busy (16-bit A, X, Y)
#define RAM_MAPCUR_EDGE 0x14E7   // bit0: cursor hit the left/right limit, bit1: top/bottom
#define READ_COMMAND 0xAF87

enum { CMD_NONE = 0, CMD_CONFIRM = 1, CMD_CANCEL = 2, CMD_MENU = 3 };

// 00:AF87 is reached through 00:AF03, which the map modes call; the browse loop calls it from
// 00:AC8E, so the second return address on the stack tells that mode apart.
#define BROWSE_RETURN 0xAC90 // 00:AC8E + 2, as JSR pushes it

static int browsing_map(void) {
    uint16_t s = cpu.s; // stack: [s+1..2] return into 00:AF03, [s+3..4] return into its caller
    return (g_wram[(uint16_t)(s + 3)] | g_wram[(uint16_t)(s + 4)] << 8) == BROWSE_RETURN;
}

static unsigned last_motion; // pointer motion already applied to the cursor

// A click is taken by the cursor routine (which runs every frame) and answered the next time the
// game asks for a command (it asks every few frames), once it has had a moment to register what
// is under the cursor.
static int pending_command;      // CMD_NONE if no click is waiting
static uint32_t pending_since;   // frame the click arrived
#define SETTLE_FRAMES 4

// leave a 65816 subroutine as RTS would, with an 8-bit result in A
static void return_from_subroutine(int has_result, uint8_t result) {
    if (has_result) {
        cpu.a = (cpu.a & 0xff00) | result;
        cpu.fz = result == 0;
        cpu.fn = result >> 7;
    }
    cpu.pc = pull16() + 1;
}

// cursor limits enforced by 00:B282; pushing past them scrolls the camera that way
#define CURSOR_MIN_X 8
#define CURSOR_MAX_X 0xE7
#define CURSOR_MIN_Y 8
#define CURSOR_MAX_Y 0xC7

static void place_cursor(int x, int y) {
    g_wram[RAM_MAPCUR_X] = x & 0xff;
    g_wram[RAM_MAPCUR_X + 1] = (x >> 8) & 0xff;
    g_wram[RAM_MAPCUR_Y] = y & 0xff;
    g_wram[RAM_MAPCUR_Y + 1] = (y >> 8) & 0xff;
    g_wram[RAM_MAPCUR_SPEED] = 0;
    g_wram[RAM_MAPCUR_LASTDX] = 0;
    g_wram[RAM_MAPCUR_LASTDY] = 0;
}

// Edge scrolling happens as soon as the pointer reaches a thin strip along the border of the picture.
#define SCROLL_STRIP 8
static int scroll_dir_x(int x) { return x < SCROLL_STRIP-ui_margin ? -1 : x >= 256+ui_margin-SCROLL_STRIP ? 1 : 0; }
static int scroll_dir_y(int y) { return y < SCROLL_STRIP ? -1 : y >= 224 - SCROLL_STRIP ? 1 : 0; }

// Pointer in the scroll strip: put the cursor just past its limit, so the game's clamp
// (00:B282) flags the edge in $14E7 and map_edge_scroll() scrolls.
static int edge_scroll(int x, int y) {
    int sx = scroll_dir_x(x), sy = scroll_dir_y(y);
    int cx = sx < 0 ? CURSOR_MIN_X - 1 : sx > 0 ? CURSOR_MAX_X + 1 : -1;
    int cy = sy < 0 ? CURSOR_MIN_Y - 1 : sy > 0 ? CURSOR_MAX_Y + 1 : -1;
    if (cx < 0 && cy < 0) return 0;
    place_cursor(cx >= 0 ? cx : x, cy >= 0 ? cy : y);
    return 1;
}

// If the camera polls before the native clamp updates its flags, allow
// a fresh push from this frame only. Never latch it across a click or load.
static int pushed_axes;
static uint32_t push_frame;
static unsigned push_motion;

#include "wide_target.h"

static int map_move_cursor(void) {
    pushed_axes = 0;
    // A stationary mouse on an edge must not fight the keys or right stick.
    // Fresh pointer motion re-arms edge scrolling.
    if (ui_pan_x || ui_pan_y) {
        held_motion=ui_motion_serial();
        edge_held=1;
    }
    int old_guide=guide_live&GUIDE_PAGE_MASK;
    ui_begin_targets("map cursor");
    if (old_guide==GUIDE_TARGET || old_guide==GUIDE_AIM_UNIT || old_guide==GUIDE_PLAY)
        guide_note(old_guide);
    if (ui_motion_age() > 1) last_motion = ui_motion_serial(); // motion while another screen was up
    int x, y, moved = 0;
    UiClick button;
    if (ui_peek_click(&x, &y, &button)) {
        ui_take_any_click(NULL);
        aim_stop(0);
        if (ui_margin && button!=UI_CLICK_RIGHT &&
            (x<CURSOR_MIN_X || x>CURSOR_MAX_X || y<CURSOR_MIN_Y || y>CURSOR_MAX_Y)) {
            last_motion=ui_motion_serial();
            aim_start(x,y);
            if(!aim_valid() || !aim_step())return 0;
            return_from_subroutine(0,0);
            return 1;
        }
        command_epoch=ui_map_epoch;
        pending_command = button == UI_CLICK_RIGHT ? CMD_CANCEL : CMD_CONFIRM;
        pending_since = g_frame_count;
        if (button != UI_CLICK_RIGHT) { place_cursor(x, y); moved = 1; }
        last_motion = ui_motion_serial();
    } else if (ui_margin && pending_command==CMD_CONFIRM && command_epoch==ui_map_epoch) {
        // Keep a quick flick from moving the target while the original
        // four-frame selection delay is running.
        moved=1;
    } else if (aim_valid()) {
        moved=aim_step();
    } else if (ui_motion_serial() != last_motion && ui_motion_age() <= 1 && ui_mouse_pos(&x, &y)) {
        last_motion = ui_motion_serial();
        if (!ui_pan_x && !ui_pan_y && edge_scroll(x, y)) {
            push_frame = g_frame_count;
            push_motion = last_motion;
            pushed_axes = (scroll_dir_x(x) != 0) | ((scroll_dir_y(y) != 0) << 1);
        } else if (ui_margin) place_cursor(limit(x,CURSOR_MIN_X,CURSOR_MAX_X),limit(y,CURSOR_MIN_Y,CURSOR_MAX_Y));
        else place_cursor(x,y);
        moved = 1;
    }
    if (!moved && !hold_edge() && ui_mouse_pos(&x, &y) && ui_motion_age() < 60 * 30 && edge_scroll(x, y)) moved = 1;
    // One native step and one update of $14DB..DD per input sample.
    // This routine serves both the free sword and the order target.
    if (!moved && !ui_tick.extra) return 0;
    return_from_subroutine(0, 0);
    return 1;
}

// At the widest native zoom the game stops polling the map cursor. Handle
// a click at the regular R check. A return from overview is never an order.
static int map_zoom_input(void) {
    int page=guide_live&GUIDE_PAGE_MASK;
    int tap=ui_take_zoom_tap(page);
    if (ram8(RAM_MAP_BUSY) || (page!=GUIDE_PLAY && page!=GUIDE_TARGET)) return 0;
    UiClick button=UI_CLICK_NONE;
    if (ram16(0x14bb)>=0x180) ui_take_any_click(&button);
    if (button==UI_CLICK_RIGHT && page==GUIDE_PLAY && !tap && !(ram8(0xa7)&0x10)) {
        command_epoch=ui_map_epoch;
        pending_command=CMD_MENU;
        pending_since=g_frame_count;
    }
    if (!tap && button!=UI_CLICK_LEFT) return 0;
    aim_stop(0);
    pending_command=CMD_NONE;
    last_motion=held_motion=ui_motion_serial();
    edge_held=1;
    // Execute the ordinary BIT test with R set. Leave held pad RAM alone.
    cpu.a=ram16(0xa7)|0x10;
    cpu.fz=0;
    cpu.fn=cpu.a>>15;
    cpu.pc=0xb4bb;
    return 1;
}

static int map_read_command(void) {
    last_browse=browsing_map();
    guide_map(last_browse);
    if (command_epoch!=ui_map_epoch) pending_command=CMD_NONE;
    if (aim_valid()) {
        if (ram8(RAM_MAP_BUSY)) return 0;
        int confirm=aim.ready && g_frame_count-(uint32_t)aim.stable>=SETTLE_FRAMES;
        if(confirm && aim.unit>=0 && (!last_browse || unit_under(ui_target_x,ui_target_y)!=aim.unit)) {
            aim_stop(1);confirm=0;
        }
        if (confirm) {
            ui_target_on = 0;
            aim.sent = 1;
            aim.issued = g_frame_count;
        }
        return_from_subroutine(1,confirm ? CMD_CONFIRM : CMD_NONE);
        return 1;
    }
    if (pending_command == CMD_NONE || g_wram[RAM_MAP_BUSY]) return 0; // keyboard / pad as usual
    if (g_frame_count - pending_since < SETTLE_FRAMES) {
        return_from_subroutine(1, CMD_NONE);
        return 1;
    }
    int cmd = pending_command;
    pending_command = CMD_NONE;
    if (cmd == CMD_CANCEL && browsing_map()) cmd = CMD_MENU;
    return_from_subroutine(1, cmd);
    return 1;
}

// Same decision as 00:B590..00:B5EA, with "direction held" coming from the pointer resting in
// the margin of the picture instead of the d-pad.
static int map_edge_scroll(void) {
    int x, y;
    if (g_wram[RAM_MAP_BUSY]) return 0;
    if (ui_margin && pending_command==CMD_CONFIRM && command_epoch==ui_map_epoch) return 0;
    if (aim_projecting()) return 0;
    // Use the game's own bounded camera step. Keep the sword or move flag
    // anchored on screen, including during a diagonal pan.
    if ((ui_pan_x || ui_pan_y) && pending_command==CMD_NONE && !ui_target_on) {
        if (ui_tick.fast && ui_pan_wait) return 0;
        if (ui_tick.extra) {
            // Continue the scroll loop without consuming another fraction
            // of right-stick travel or moving the camera a second time.
            cpu.pc=0xB5EF;
            return 1;
        }
        // The native camera multiplies the request by the map scale
        // and discards fractions. At 0.5x, one input unit would vanish.
        // Accumulate in whole map steps, then encode for that zoom.
        int unit=ram16(0x14bb)<0x100 ? 2 : 1;
        int dx=unit*ui_pan_step(PAN_FIELD_X,6/unit);
        int dy=unit*ui_pan_step(PAN_FIELD_Y,6/unit);
        if (!dx && !dy) {
            // An empty fractional pan returns to the regular map loop.
            // Match its $AF03 idle interval in input samples, or a light
            // tilt will still accumulate faster as the simulation speeds up.
            static const int wait[]={12,8,4,1}; // 00:AF2F, indexed by Options
            int setting=ram8(0x165C);
            ui_pan_wait=setting<4 ? wait[setting] : 0;
            return 0;
        }
        cpu.x=(uint16_t)dx;
        cpu.y=(uint16_t)dy;
        cpu.fm=0;
        cpu.pc=EDGE_SCROLL_APPLY;
        return 1;
    }
    // An extra tick has no new cursor delta for the native clamp.
    // Keep the scroll loop active if the pad is still pushing outward.
    if (ui_tick.extra) {
        int pad=ram8(0xA8);
        int cx=ram16(RAM_MAPCUR_X),cy=ram16(RAM_MAPCUR_Y);
        if (((pad&2) && cx==CURSOR_MIN_X) || ((pad&1) && cx==CURSOR_MAX_X) ||
            ((pad&8) && cy==CURSOR_MIN_Y) || ((pad&4) && cy==CURSOR_MAX_Y)) {
            cpu.pc=0xB5EF;
            return 1;
        }
    }
    if (hold_edge() || !ui_mouse_pos(&x, &y) || ui_motion_age() >= 60 * 30) return 0;
    int edge = g_wram[RAM_MAPCUR_EDGE];
    if (push_frame == g_frame_count && push_motion == ui_motion_serial() && ui_map_active())
        edge |= pushed_axes;
    pushed_axes = 0;
    int dx = 0, dy = 0;
    if (edge & 1) dx = 6 * scroll_dir_x(x);
    if (edge & 2) dy = 6 * scroll_dir_y(y);
    if (!dx && !dy) return 0; // not pushing against an edge with the mouse: original code
    cpu.x = dx & 0xffff;
    cpu.y = dy & 0xffff;
    cpu.fm = 0;
    cpu.pc = EDGE_SCROLL_APPLY;
    return 1;
}

// Skip only the user-initiated JSR $B64A at the edge and grip call
// sites. Their normal busy flag and cleanup still run. Automatic camera
// moves (e.g. View Destination) use their own game clock.
static int manual_camera_step(void) {
    if (!ui_tick.extra) return 0;
    cpu.pc+=3;
    return 1;
}

// VIEW DESTINATION does not use the regular map command result. Its
// own loop checks only the A/B bits after the camera finishes. Enter
// the same cleanup path as a pad press, without forcing any pad state,
// changing a movement order or skipping the camera animation.
static int destination_poll(void) {
    if (!ui_destination_active()) {
        aim_stop(0);
        pending_command = CMD_NONE;
        pushed_axes = 0;
        ui_begin_targets("map: view destination");
    }
    guide_note(ram8(RAM_MAP_BUSY) ? GUIDE_CAMERA : GUIDE_VIEW);
    if (cpu.pc == 0xAE78 && !ram8(RAM_MAP_BUSY)) {
        UiClick button;
        if (ui_take_any_click(&button) && (button == UI_CLICK_LEFT || button == UI_CLICK_RIGHT)) {
            cpu.pc = 0xAE88;
            return 1;
        }
    }
    return 0;
}

static int destination_exit(void) {
    // Do not pass a dismissal to the next map poll, even at the border.
    ui_begin_targets(NULL);
    last_motion = held_motion = ui_motion_serial();
    edge_held = 1;
    return 0;
}

void world_map_install(void) {
    hook_register(HOOK_KEY(0,0xB4B9,0,0), map_zoom_input, "map zoom click and tap");
    hook_register(HOOK_KEY(0, 0xAE6E, 1, 0), destination_poll, "view destination camera");
    hook_register(HOOK_KEY(0, 0xAE78, 1, 0), destination_poll, "view destination mouse");
    hook_register(HOOK_KEY(0, 0xAE88, 1, 0), destination_exit, "view destination return");
    hook_register(HOOK_KEY(0, 0xF5F0, 1, 0), map_side_sprite, "wide unit and flag sprites");
    hook_register(HOOK_KEY(0, 0xB301, 1, 0), map_project_target, "wide map coordinates");
    hook_register(HOOK_KEY(0, 0xB3FE, 1, 0), map_target_bounds, "wide town and unit selection");
    hook_register(HOOK_KEY(0, 0xB40A, 1, 0), map_target_bounds, "wide unit selection");
    hook_register(HOOK_KEY(0, EDGE_SCROLL_APPLY, 0, 0), manual_camera_step, "map edge pace");
    hook_register(HOOK_KEY(0, 0xB63E, 0, 0), manual_camera_step, "map grip pace");
    hook_register(HOOK_KEY(0x00, EDGE_SCROLL, 1, 0), map_edge_scroll, "map edge scrolling");
    hook_register(HOOK_KEY(0x00, MOVE_CURSOR, 1, 0), map_move_cursor, "map cursor follows mouse");
    hook_register(HOOK_KEY(0x00, READ_COMMAND, 1, 0), map_read_command, "map command from click");
}
