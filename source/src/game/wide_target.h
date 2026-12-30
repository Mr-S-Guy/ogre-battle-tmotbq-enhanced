// HD5. Keep screen hit testing separate from the map position used by
// pathfinding. Never send a camera command to resolve a mouse click.
#pragma once
#include <stdlib.h>
#include "wide.h"

static struct {
    int mx, my, unit, grab_x, grab_y, ready, sent;
    uint32_t started, stable, issued;
    unsigned epoch;
} aim;
static unsigned command_epoch;
static int last_browse;
static int limit(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// A click in the edge strip should not turn into a continuous pan when
// the player releases the button. Moving the pointer re-arms scrolling.
// Route calculation can outlive the input-owner timer. Keep the lock
// across that gap. Pointer leave also forces a fresh motion on return.
static unsigned held_motion;
static int edge_held;
static int hold_edge(void) {
    if (held_motion != ui_motion_serial())
        edge_held = 0;
    return edge_held;
}

static int unit_under(int x, int y) {
    // Same signed inequalities as 00:B40C. Ignore unused/off-map slots.
    for (int i = 0; i < 20; i++) {
        int u = (int16_t)ram16(0x14ed+2*i), v = (int16_t)ram16(0x1517+2*i);
        if ((u == 0 && v == 0) || (u == -1 && v == -1) || v < -15 || v >= 224) continue;
        if (x > u && x <= u+16 && y > v && y <= v+16) return i;
    }
    return -1;
}

static void aim_stop(int failed) {
    ui_target_on = aim.sent = 0;
    if (failed) ui_target_failed = 1;
}
static int aim_valid(void) {
    if (!ui_target_on) return 0;
    if (!ui_margin || aim.epoch != ui_map_epoch || !ui_map_active()) { aim_stop(0); return 0; }
    if (g_frame_count - aim.started > 240) { aim_stop(1); return 0; }
    return 1;
}

static int in_stage(int mx, int my) {
    // Native stage dimensions are in 8-pixel tiles (00:B312, 00:B332).
    return (unsigned)mx < 8u * ram16(0x14d3) && (unsigned)my < 8u * ram16(0x14d5);
}
static void aim_start(int x, int y) {
    pending_command = CMD_NONE;
    ui_target_x = x;
    ui_target_y = y;
    aim.epoch = ui_map_epoch;
    aim.started = g_frame_count;
    aim.unit = last_browse ? unit_under(x,y) : -1;
    if (aim.unit >= 0) {
        // Preserve the exact point within a sprite, including at a town.
        aim.grab_x = x - (int16_t)ram16(0x14ed+2*aim.unit);
        aim.grab_y = y - (int16_t)ram16(0x1517+2*aim.unit);
    }
    aim.ready = aim.sent = 0;
    ui_target_on = 1;
    edge_held = 1;
    held_motion = ui_motion_serial();
    if (!ppu_m7_to_map(x,y,&aim.mx,&aim.my) ||
        (aim.unit < 0 && !in_stage(aim.mx,aim.my))) aim_stop(1);
}
static int aim_step(void) {
    int x = ui_target_x, y = ui_target_y;
    if (aim.unit >= 0) {
        // Track a marching unit through the ordinary four-frame click delay.
        int u = (int16_t)ram16(0x14ed + 2*aim.unit), v = (int16_t)ram16(0x1517 + 2*aim.unit);
        if (abs(u+8-x) > 48 || abs(v+8-y) > 40 || (u == -1 && v == -1) || (u == 0 && v == 0)) {
            aim_stop(1);
            return 0;
        }
        x = limit(u+aim.grab_x, -ui_margin, 255+ui_margin);
        y = limit(v+aim.grab_y, 0, 223);
        if (!ppu_m7_to_map(x,y,&aim.mx,&aim.my) || !in_stage(aim.mx,aim.my)) {
            aim_stop(1);
            return 0;
        }
    } else if (!ppu_map_to_screen(aim.mx,aim.my,x,y,&x,&y)) {
        if (!ram8(RAM_MAP_BUSY)) aim_stop(1);
        return 0;
    }
    ui_target_x = x;
    ui_target_y = y;
    // Keep the cursor storage in range for the original menus and scripts.
    place_cursor(limit(x,CURSOR_MIN_X,CURSOR_MAX_X), limit(y,CURSOR_MIN_Y,CURSOR_MAX_Y));
    if (ram8(RAM_MAP_BUSY)) aim.ready = 0;
    else if (!aim.ready) { aim.ready = 1; aim.stable = g_frame_count; }
    return 1;
}

// A browse confirm recalculates the cursor again and then queries the
// occupants (00:ACD3). Keep the point until that command has consumed it,
// even when an interrupt separates those two calls.
static int aim_projecting(void) {
    return aim_valid() || (aim.sent && aim.epoch == ui_map_epoch && ui_margin &&
                            ui_map_active() && g_frame_count - aim.issued <= 8);
}
static int map_project_target(void) {
    // At 00:B301 X,Y hold the result of the ordinary cursor projection.
    // Continue through the normal map limits, terrain and order routines.
    if (aim_projecting()) {
        cpu.x = (uint16_t)aim.mx;
        cpu.y = (uint16_t)aim.my;
    }
    return 0;
}
static void hit_word(unsigned offset, int v) {
    g_wram[offset] = (uint8_t)v;
    g_wram[offset+1] = (uint8_t)((uint16_t)v >> 8);
}
static int map_target_bounds(void) {
    // Both the terrain-occupied and empty paths converge on the native
    // signed 16-bit unit loop. Replace just its scratch rectangle. This
    // preserves stacked units, towns, enemies and native selection order.
    if (aim_projecting() && cpu.d == 0) {
        hit_word(0x18, ui_target_x-16);
        hit_word(0x1a, ui_target_x);
        hit_word(0x1c, ui_target_y-16);
        hit_word(0x1e, ui_target_y);
    }
    return 0;
}

// The map already submits each visible unit in draw order. The generic
// sprite helper normally hides everything beyond x=255 or left of -63.
// Keep only the map's unit and destination submissions that enter the
// extra strips. The OAM encoder at F5FA takes bit 8 from the sign of X.
static int map_side_sprite(void) {
    if (!wide_capture || !ui_margin) return 0;
    int x = (int16_t)cpu.x, slot = cpu.a & 255;
    if ((x >= -63 && x < 256) || x < -WIDE_LIMIT || x+16 <= -ui_margin ||
        x >= 256+ui_margin || slot < 0x40 || slot > 0x54) return 0;
    uint16_t ret = ram16((uint16_t)(cpu.s+1));
    if (ret != 0xb875 && ret != 0xb8f0) return 0;
    if (x >= 256) cpu.x = (uint16_t)(x-512);
    cpu.pc = 0xf5fa;
    return 1;
}
