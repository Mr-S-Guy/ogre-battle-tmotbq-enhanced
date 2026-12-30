// The move hint is host UI state. $1C4F belongs to the game's town data.
#pragma once
#include <stdint.h>
extern int move_hint_seen;
void orders_install(void);

// Cosmetic continuation of a MOVE flag. Never expose it to hit testing.
typedef struct { int slot, x, y; uint8_t tile; } OrderFlag;
void order_flag_clear(void);
OrderFlag order_flag_for_frame(const uint8_t *objects);
