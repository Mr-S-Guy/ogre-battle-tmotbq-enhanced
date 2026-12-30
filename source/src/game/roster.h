// Edit Units uses a circular 64-tile BG1. Three columns have native widgets.
// Each staged neighbor also has clickable panels when visible in widescreen.
#pragma once
#include "wram.h"
enum {
    ROSTER_ROWS = 3, ROSTER_PITCH = 80, ROSTER_EDGE = 8,
    ROSTER_NEXT = ROSTER_ROWS * 3, ROSTER_MARGIN = ROSTER_PITCH - ROSTER_EDGE
};
static inline int roster_item(int slot) {
    if (slot < 0 || RAM_PANEL_ITEM + slot >= RAM_WIDGET_END) return 0xff;
    return ram8(RAM_PANEL_ITEM + slot);
}

size_t roster_pick_bytes(const uint8_t *data, size_t n);
void roster_pick_state(StateIO *s);
