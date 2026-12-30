// HD4, 2026-12-26. Additional Mode 7 pixels are presentation data only.
// Logical x is relative to the original left edge and can be negative.
#pragma once
#include <stdint.h>
#define WIDE_LIMIT 128
extern int wide_capture;
void wide_repaint_map(void);
const uint32_t *wide_center(void);
// Visible Mode 7 scanlines and the paired stage HUD are tracked even in
// a window so a menu can restore fullscreen without another cursor poll.
extern int wide_rows, wide_stage_hud;
extern uint32_t wide_pixels[224][256]; // index 0 = x256, 255 = x-1
int ppu_m7_to_map(int x,int row,int *mx,int *my);
int ppu_map_to_screen(int mx,int my,int hint_x,int hint_y,int *sx,int *sy);
// Identify a side unit even when the game culled its sprite from OAM.
void wide_mark_units(int margin);

// Presentation data only. Never enter the emulated state or advance a tick.
enum { WIDE_PREVIEW_LIMIT=384*1024 };
int wide_pack_view(void *dst);
int wide_restore_view(const void *src,int size);
