// HD9. Player MOVE commands only. Leave target projection, route construction,
// movement speed, the simulation clock, and enemy decisions to the game.
#include "orders.h"
#include "name_session.h"
#include "cpu.h"
#include "hooks.h"
#include "wram.h"
#include "wide.h"

int move_hint_seen;

// HD10. The native MOVE loop animates the marker until the route is
// ready. Continue only its remaining display time in the renderer.
enum { FLAG_TICKS = 120 };
static struct {
    int active, stage, mx, my, x, y;
    int previous_x, previous_y;
    uint16_t start, projected;
} marker;

// The temporary New Game grid has its own clock and a private PPU reset.
void order_flag_clear(void) { if (!rename_active()) marker.active = 0; }

static void keep_order_flag(void) {
    marker.active = 0;
    unsigned unit = ram16(0x20);
    if (unit >= 20 || (unit & 1) || !ram8(0x19a6 + unit) || ram16(0x1901) == 0x7fff) return;
    // Original start tick from PEI $51, before PLY discards it. Count
    // the frames already displayed, including a route loaded mid-search.
    uint16_t start = ram16((uint16_t)(cpu.s+1));
    uint16_t spent = (uint16_t)(ram16(0x51) - start);
    if (spent >= FLAG_TICKS) return;
    marker.projected = marker.start = start;
    marker.stage = ram8(0x15fc);
    marker.mx = ram16(0x18d7) >> 4;
    marker.my = ram16(0x1901) >> 4;
    marker.previous_x = marker.x = (int16_t)ram16(0x1515);
    marker.previous_y = marker.y = (int16_t)ram16(0x153f);
    marker.active = 1;
}

// Match the camera's 16 by 8 divider (00:889F). It scales both
// arguments to fit and shifts the quotient back after truncation.
static int project_div(int64_t n, int d) {
    int shift = 0, negative = n < 0;
    if (negative) n = -n;
    while (n > 65535) { n >>= 1; ++shift; }
    while (d > 255) { d >>= 1; --shift; }
    int64_t q = n / d;
    q = shift < 0 ? q >> -shift : q << shift;
    if (q > 32767) q = 32767;
    return negative ? -(int)q : (int)q;
}

// B7C5 follows camera setup and precedes the unit projection loop.
// Read the same perspective parameters as CB22 without restoring the
// game's own marker, touching map input or forcing a camera update.
static int project_order_flag(void) {
    if (!marker.active || cpu.d || ram16(0x1901) != 0x7fff) return 0;
    // The camera may already be preparing the next picture in vblank.
    // Keep the previous position for the picture about to be scanned.
    uint16_t tick = ram16(0x51);
    if (marker.projected != tick) {
        marker.previous_x = marker.x;
        marker.previous_y = marker.y;
        marker.projected = tick;
    }
    int scale = (int16_t)ram16(0x14);
    int horizon = (int16_t)ram16(0x1a);
    int dx = marker.mx - (int16_t)ram16(0x1c) - 128;
    int dy = (int16_t)ram16(0x1e) + 112 - marker.my;
    marker.y = 224;
    if (scale <= 0 || scale + dy <= 0) return 0;
    int64_t base = (int16_t)ram16(0x18) * 65536LL + ram16(0x16);
    int row = project_div(base + (int64_t)dy * horizon, scale + dy);
    marker.x = project_div((int64_t)dx * (row - horizon), scale) + (int16_t)ram16(0xc1) + 127;
    marker.y = row - 14;
    return 0;
}

OrderFlag order_flag_for_frame(const uint8_t *objects) {
    OrderFlag none = { .slot = -1 };
    if (!marker.active || rename_active()) return none;
    // Use the original 16-bit tick. A route can finish in vblank,
    // before the video frame counter advances to match this tick.
    uint16_t tick = ram16(0x51);
    uint16_t age = (uint16_t)(tick - marker.start);
    if (age > FLAG_TICKS || ram8(0x15fc) != marker.stage || ram16(0x1901) != 0x7fff) {
        order_flag_clear(); // new MOVE, native View Destination, or expiry
        return none;
    }
    int x = marker.projected == tick ? marker.previous_x : marker.x;
    int y = marker.projected == tick ? marker.previous_y : marker.y;
    if (!age || y <= -16 || y >= 224 || x <= -WIDE_LIMIT-16 || x >= 256+WIDE_LIMIT) return none;
    // The flag stays in the depth-sorted unit list as a hidden sprite.
    // Resolve its actual display slot every frame. Read animation tiles
    // from the installation without charging emulated CPU cycles.
    const uint8_t *page = g_rptr[0x00b];
    if (!page) return none;
    const uint8_t *anim = page + 0x8ab;
    for (int i = 0x40; i <= 0x54; ++i) {
        const uint8_t *s = objects + 4*i;
        if (s[0] != 1 || s[1] != 224 || !(objects[512+i/4] & (1 << (2*(i%4))))) continue;
        for (int f = 0; f < 8; f += 2) {
            if (s[2] != anim[f] || s[3] != anim[f+1]) continue;
            // The sprite submitted on tick T is displayed on tick T+1.
            unsigned frame = ((tick - 1u) >> 2) & 3;
            return (OrderFlag){i, x, y, anim[2*frame]};
        }
    }
    return none;
}

static int begin_stage(void) {
    order_flag_clear();
    move_hint_seen = 0;
    return 0;
}

// Only the Stage 0 instruction at AD54. Let the game decide if it is
// eligible and let the first instance follow the normal page/close path.
static int move_hint(void) {
    if (ram8(0x15fc) != 0 || !ram8(0x1c4f)) return 0;
    if (!move_hint_seen) {
        move_hint_seen = 1;
        return 0;
    }
    cpu.pc = 0xad62;
    return 1;
}

// ADF0 still waits for the route worker. ADF2..AE00 then waits for at
// least 120 ticks, even with a finished route. Resume at the game's PLY
// so stack cleanup, the flag, invalid routes and the exit are unchanged.
static int route_done(void) {
    if (cpu.x != 0xffff || ram16(0x1660) != 0xffff) return 0;
    keep_order_flag();
    cpu.a = cpu.y = FLAG_TICKS;
    cpu.fc = cpu.fz = 1;
    cpu.fn = cpu.fv = 0;
    cpu.pc = 0xae01;
    return 1;
}

// Within 00:D4FE a cell is a byte offset into two 64 x 64 word arrays.
// The active order and the worker's own unit offset must agree. Ignore
// other tasks, including enemy path searches and nonstandard CPU modes.
enum { COST = 0x8f28, PREV = 0xaf28, CELLS_END = 0x2000, INF = 0x7fff };
static int player_search(void) {
    unsigned unit = ram16(0x1660);
    return unit < 20 && !(unit & 1) && unit == ram16(0x1c) &&
           !cpu.d && !cpu.fd && cpu.db == 0x7e;
}

static void store_word(unsigned where, uint16_t value) {
    g_wram[where] = (uint8_t)value;
    g_wram[where + 1] = value >> 8;
}

// The worker expands one chain at a time. Use its own neighbour order,
// terrain samples, diagonal lookup and strict tie breaking. The original
// code handles each final cell, restoring its scratch and CPU registers.
static int expand_route(void) {
    int at = cpu.x;
    const uint8_t *table = g_rptr[0x00d], *diagonal = g_rptr[0x07d];
    if (!player_search() || !table || !diagonal || at >= CELLS_END || (at & 1)) return 0;
    int delta[8], sample1[8], sample2[8];
    for (int i = 0; i < 8; i++) {
        const uint8_t *p = table + 0x671 + 2*i;
        delta[i] = (int16_t)(p[0] | p[1] << 8);
        sample1[i] = p[16] | p[17] << 8;
        sample2[i] = p[32] | p[33] << 8;
        if ((delta[i] & 1) || sample1[i] > 0x6000 || sample2[i] > 0x6000) return 0;
    }
    for (;;) {
        int best = INF, next = at;
        g_wram[PREV + at + 1] |= 0x80;
        int cost = ram16(COST + at);
        for (int i = 0; i < 8; i++) {
            int to = at + delta[i];
            if ((unsigned)to >= CELLS_END || (ram16(PREV + to) & 0x8000)) continue;
            int dx = (at & 126) - (to & 126);
            if (dx < -2 || dx > 2) continue;
            int a = ram8(0x18000 + at + sample1[i]);
            int b = ram8(0x18000 + at + sample2[i]);
            int sum = ram8(0xcf28 + a) + ram8(0xcf28 + b);
            int value = ram16(COST + to);
            if (sum < 256) {
                int step = i < 4 ? sum : diagonal[0x8b9 + sum];
                uint16_t candidate = (uint16_t)(cost + step);
                if (candidate < value) {
                    value = candidate;
                    store_word(COST + to, candidate);
                    store_word(PREV + to, (uint16_t)at);
                }
            }
            if (value < best) {
                best = value;
                next = to;
            }
        }
        if (best == INF) break;
        at = next;
    }
    cpu.x = (uint16_t)at;
    return 0;
}

// Skip the linear scan over cells already settled or still unreachable.
// Keep the original PHX/PLX pair, including at the very end of the grid.
static int resume_route(void) {
    if (!player_search()) return 0;
    int i = 0;
    for (; i < CELLS_END-2; i += 2)
        if (!(ram16(PREV+i) & 0x8000) && ram16(COST+i) != INF) break;
    cpu.x = (uint16_t)i;
    cpu.pc = 0xd595;
    return 1;
}

void orders_install(void) {
    hook_register(HOOK_KEY(5, 0x8000, 1, 0), begin_stage, "reset tutorial on stage entry");
    hook_register(HOOK_KEY(0, 0xad54, 1, 0), move_hint, "tutorial move instruction");
    hook_register(HOOK_KEY(0, 0xadf2, 1, 0), route_done, "resume when MOVE is ready");
    hook_register(HOOK_KEY(0, 0xb7c5, 1, 0), project_order_flag, "project MOVE flag");
    hook_register(HOOK_KEY(0, 0xd5b3, 1, 0), expand_route, "player route chain");
    hook_register(HOOK_KEY(0, 0xd592, 1, 0), resume_route, "player route scan");
}
