// Native mouse UI layer.
//
// Game modules publish the things the player can click this frame as UiTargets (a screen
// rectangle plus an id). The frontend feeds in mouse movement and clicks. Each frame the game
// modules ask "was one of my targets clicked?" and act on it by calling into the game's own
// logic. Hovered targets get a highlight drawn over the picture.
#pragma once
#include <stdint.h>

typedef struct {
    int x, y, w, h; // SNES screen pixels (256x224)
    int id;         // meaning is up to the publishing module
} UiTarget;

// Middle click asks for an option's info page where the game has one (the Select button);
// screens without one treat it like a left click.
typedef enum { UI_CLICK_NONE, UI_CLICK_LEFT, UI_CLICK_RIGHT, UI_CLICK_MIDDLE } UiClick;

// --- frontend side
void ui_mouse_move(int x, int y);
void ui_mouse_click(int x, int y, UiClick button);
void ui_mouse_wheel(int steps);     // wheel steps, positive = up / away from the user; accumulates
void ui_end_frame(void);            // drops clicks and wheel steps nobody wanted
void ui_draw_overlay(uint32_t *px); // hover highlight on a 256x224 ARGB copy of the frame

// --- game-module side
void ui_begin_targets(const char *owner);
// Published by the title input poll. 0 elsewhere, 1 for New Game, 2 with Continue.
extern int ui_title_choices;
// A prompt owns its own clicks. Confinement must not enable map input.
void ui_begin_dialog(const char *owner);
int ui_dialog_active(void);
void ui_add_target(int x, int y, int w, int h, int id);
int ui_hovered_target(void);              // id under the mouse, or -1
int ui_hover_moved(void);                 // like ui_hovered_target, but only right after the mouse
                                          // moved (so a resting pointer never fights the keyboard)
int ui_take_click(UiClick *button);       // returns target id that was clicked, -1 if the click
                                          // missed every target, -2 if there was no click
int ui_take_any_click(UiClick *button);   // consume a click anywhere (e.g. "click to continue")
int ui_take_wheel(void);                  // wheel steps since the last take (positive = up), 0 if none
int ui_peek_click(int *x, int *y, UiClick *button); // is a click pending? (does not consume)
int ui_mouse_pos(int *x, int *y);         // 0 if the pointer is outside the game picture
unsigned ui_motion_serial(void);          // increases every time the pointer actually moves
int ui_motion_age(void);                  // frames since the pointer last moved
// Signed camera velocity for one frame, independent of cursor directions.
enum { UI_PAN_FULL=256 };
typedef enum { PAN_FIELD_X, PAN_FIELD_Y, PAN_WORLD_X } UiPanAxis;
// Extra simulation ticks between two real input samples. They can process
// commands and clicks, but must not accelerate held pointer movement.
typedef struct { unsigned sample; int extra, fast; } UiTick;
extern UiTick ui_tick;
void ui_begin_tick(int index,int batch);
extern int ui_pan_x, ui_pan_y, ui_pan_wait;
int ui_pan_step(UiPanAxis axis,int full);

// Align multi-row choices to the menu and clip overlapping regions.
void ui_list_fit(UiTarget *a, int n);
void ui_hd_overlay(uint32_t *out,int scale);

// Display-only cursor. Do not change the game's selection or mouse input
// to hide an inactive hand. The frame keeps the pixels beneath it.
typedef enum {
    UI_POINTER_NONE, UI_POINTER_MENU, UI_POINTER_STAGE, UI_POINTER_WORLD, UI_POINTER_DECK,
    UI_POINTER_INACTIVE, UI_POINTER_NAME, UI_POINTER_BATTLE, UI_POINTER_LIST,
    UI_POINTER_ICON
} UiPointer;
extern int ui_native_pointer;
void ui_pointer_frame(void);
void ui_pointer_pixel(UiPointer kind, int x, int y, uint32_t under);
void ui_pointer_region(UiPointer kind, int x, int y, int w, int h);
void ui_list_hand_cell(int x, int y);
void ui_list_panel(int x, int y, int rows, int pitch);
void ui_find_list_hand(const uint32_t *frame);
void ui_pointer_choose(int x, int y, int enabled, int paused, int recent, int pad);
void ui_pointer_cover(uint32_t *center, uint32_t strips[][258]);
int ui_menu_sword(void);
UiPointer ui_visible_pointer(void);
void ui_pointer_leave(void);
void ui_pointer_cancel(void);
int ui_take_zoom_tap(int page);
int ui_map_active(void);
// View Destination waits for a single dismiss action and has no map cursor.
int ui_destination_active(void);
void ui_map_reset(void);

// HD4. Origin is fixed at the left of the original 256 pixel picture.
extern int ui_margin, ui_target_x, ui_target_y, ui_target_on, ui_target_failed;
extern unsigned ui_map_epoch;
void ui_change_margin(int margin);

// Edit Units owns a wide layout independently of the battlefield cursor.
// The campaign parchment is separate from the Mode 7 battlefield.
extern int ui_world_active;
extern int ui_editor_active;
void ui_set_editor(int active);
void ui_add_editor_side(UiTarget panel);
void ui_clear_editor_sides(void);
const UiTarget *ui_editor_hit(int x, int y);
