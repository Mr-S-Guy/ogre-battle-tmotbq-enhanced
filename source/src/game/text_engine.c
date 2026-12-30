// Text engine: native mouse handling for choices inside a text window.
//
//  (The "next page" prompt, 00:DBAF, is a simple OK prompt and lives in prompts.c.)
//
//  * Number prompt (00:DCC0 .. 00:DDA5, e.g. "How many would you like to buy?"): a two-digit
//    amount with a cursor under one digit. Hovering a digit puts the cursor on it, the wheel
//    changes the hovered digit by one (tens or ones, as up/down on the pad does; with the pointer
//    elsewhere it changes the digit under the cursor), clicking the
//    number accepts it and right-click cancels. All of it runs through the prompt's own code, so
//    the 1..max clamp and the redraw are the game's.
//
//  * Choice prompt (00:E8C7 .. 00:EA07): the options are a table of (row, column) text cells at
//    $1273; $26 is the option under the cursor. Every option becomes a clickable rectangle on
//    the text window. Hovering moves the game's cursor onto it (through the game's own
//    cursor-move routine, so the marker and sound behave exactly as with the d-pad); clicking
//    confirms it through the game's own confirm path; right-click cancels the same way B does.
//    Where the prompt lets Select through (shop lists: item description), middle-click does that.
#include "cpu.h"
#include "guide_page.h"
#include "hooks.h"
#include "../ui/ui.h"
#include "wram.h"

// ------------------------------------------------------------------ choice prompt
// Hooked where the prompt checks the joypad each frame (00:E8D9, A 8-bit, X/Y 16-bit).
#define CHOICE_POLL 0xE8D9
#define CHOICE_CONFIRM 0xE8E4 // stores $26 into the result, plays the confirm sound, exits
#define CHOICE_CANCEL 0xE8FF  // same, with the "cancelled" bit set
#define CHOICE_MOVE 0xE985    // moves the cursor by ($22, $23) and redraws the marker
#define CHOICE_SELECT 0xE96A  // same as confirm, with the "select" bits set (info pages)
#define CHOICE_SELECT_EXITS 0x40 // RAM_CHOICE_FLAGS: Select leaves the prompt

typedef struct {
    int row, col;
    int x, y, w, h; // clickable area on screen
} ChoiceOption;

// A list usually starts at tile $100. The five-column Buy panel adds
// a 32-pixel column (tile $00c) immediately to its left. Check the
// neighbouring sprites so the other lists keep their original origin.
#define RAM_SHADOW_OAM 0x0100
static int visible_large_sprite(int i) {
    int bits = ram8(RAM_SHADOW_OAM + 512 + i / 4);
    return ((bits >> ((i % 4) * 2)) & 3) == 2; // large, X high bit clear
}
static void sprite_window_origin(int *x, int *y) {
    for (int i = 0; i < 128; i++) {
        uint32_t e = RAM_SHADOW_OAM + 4 * i;
        int sy = ram8(e + 1);
        if (sy >= 224 || ram8(e + 2) != 0 || !(ram8(e + 3) & 1)) continue;
        *x = ram8(e);
        *y = sy;
        if (i > 0 && ram8(e - 2) == 0x0c && ram8(e - 1) == (ram8(e + 3) & ~1) &&
            ram8(e - 4) + 32 == *x && ram8(e - 3) == sy &&
            visible_large_sprite(i - 1) && visible_large_sprite(i))
            *x -= 32;
        return;
    }
}

// Top-left of a grid of 32x32 sprites that shows tiles base, base+4, ... left to right (other
// sprites may show the same tile, e.g. a 16x16 cursor). Returns 0 when there is none.
static int sprite_grid_origin(int base, int *x, int *y) {
    for (int i = 0; i < 128; i++) {
        uint32_t e = RAM_SHADOW_OAM + 4 * i;
        int sx = ram8(e), sy = ram8(e + 1);
        if (ram8(e + 2) != (base & 0xff) || (ram8(e + 3) & 1) != (base >> 8) || sy >= 224) continue;
        for (int k = 0; k < 128; k++) {
            uint32_t f = RAM_SHADOW_OAM + 4 * k;
            if (ram8(f + 2) == ((base + 4) & 0xff) && (ram8(f + 3) & 1) == ((base + 4) >> 8) &&
                ram8(f) == ((sx + 32) & 0xff) && ram8(f + 1) == sy) {
                *x = sx;
                *y = sy;
                return 1;
            }
        }
    }
    return 0;
}

// Where a text cell is on screen. The game draws the choice marker at
// cell = option cell + window origin + margin (00:EA2A); how big a cell is depends on the window:
//  * kind 7, sprite text box: 6x16-pixel cells, offset by the box position ($0445, $0443);
//  * kind 6, sprite list window: 8x8 cells, positioned by the sprite grid;
//  * kind 2, background window: 8-pixel columns, rows of 6.5 pixels (two rows per 13-pixel line).
// Returns 0 for window kinds whose geometry is not known yet (the keyboard still works there).
static int text_cell_rect(int cell_col, int cell_row, int ncols, int *x, int *y, int *w, int *h) {
    int org_col = ram8(RAM_TEXT_ORG_COL), org_row = ram8(RAM_TEXT_ORG_ROW);
    switch (ram8(RAM_TEXT_WINDOW_KIND)) {
    case 6: {
        // The screen coordinates come from the window's first sprite.
        int in_col = cell_col - org_col, in_row = cell_row - org_row; // cells inside the window
        int ox = 4 * org_col, oy = 8 + 8 * org_row;   // where list windows usually sit
        sprite_window_origin(&ox, &oy);
        *x = ox + 8 * in_col - 2;
        *w = 8 * ncols + 4;
        *y = oy + 8 * in_row - 3;
        *h = 14;
        return 1;
    }
    case 7: {
        int wx = (int16_t)ram16(RAM_TEXTWIN_X), wy = (int16_t)ram16(RAM_TEXTWIN_Y);
        *w = 6 * ncols;
        *h = 16;
        // Some screens draw their own boxes. Use the sprite grid when the
        // stored position is far from the visible box.
        int gx, gy;
        int grid = sprite_grid_origin(0x000, &gx, &gy);
        if (grid && (gy - wy > 24 || wy - gy > 24)) { wx = gx; wy = gy; }
        // A box drawn on a scene with its own text origin row (org_row > 0, e.g. the "pull a card?" question
        // over the zoomed-in town on the stage map) counts its rows from that origin: use the sprite grid.
        if (!(grid && org_row) && wx >= -256 && wx < 256 && wy >= -256 && wy < 256) {
            *x = wx + 6 * cell_col - 2;
            *y = wy + 16 * cell_row - 1;
            return 1;
        }
        // On the world map the box position is not kept there: the box is a grid of 32x32
        // sprites from tile $000; its text lines start 14 pixels into the box, 16 apart.
        int sx, sy;
        if (!sprite_grid_origin(0x000, &sx, &sy)) return 0;
        *x = sx + 6 * cell_col - 2;
        *y = sy + 14 + 16 * (cell_row - org_row) - 1;
        return 1;
    }
    case 2:
        *x = 8 * cell_col - 2;
        *w = 8 * ncols;
        *y = (13 * cell_row - 7) / 2 - 3;
        *h = 13;
        return 1;
    }
    return 0;
}

// The New Game dispatcher (04:E737, 04:E9BF and 04:E9D0) reuses
// RAM_TEXTWIN_Y for the horizontal name cursor. It advances eight pixels
// per character (04:EC1C). It is never a window Y in these three prompts.
static int new_game_choice(void) {
    if (ram8(0xCA) != 3 || ram8(RAM_TEXT_WINDOW_KIND) != 7) return 0;
    int screen = ram8(0xCB), step = ram8(0xCC);
    return (screen == 2 && step == 2) ||                 // confirm name
           (screen == 3 && (step == 1 || step == 5));  // sex and tarot answers
}

static int read_choice_options(ChoiceOption *opt, int max, int opening) {
    int n = ram8(RAM_CHOICE_COUNT);
    if (n > max) n = max;
    int org_col = ram8(RAM_TEXT_ORG_COL) + ram8(RAM_TEXT_MARGIN_COL);
    int org_row = ram8(RAM_TEXT_ORG_ROW) + ram8(RAM_TEXT_MARGIN_ROW);
    int last_col = ram8(RAM_CHOICE_MAXCOL);
    int box_x = 0, box_y = 0;
    if (opening) {
        // These screens use a 6 x 16 text grid. Use the actual sprite
        // origin, or the opening layout while the sprites are being built.
        // Other graphics in this scene can also use tiles $000 and $004.
        box_x = ram8(RAM_TEXTWIN_X);
        int gx, gy;
        box_y = sprite_grid_origin(0, &gx, &gy) && gx == box_x ? gy : 152;
    }
    for (int k = 0; k < n; k++) {
        opt[k].row = ram8(RAM_CHOICE_TABLE + 2 * k);
        opt[k].col = ram8(RAM_CHOICE_TABLE + 2 * k + 1);
    }
    for (int k = 0; k < n; k++) {
        // an option runs from its marker cell to the next option on the same row (or line end)
        int end_col = last_col + 1;
        for (int j = 0; j < n; j++)
            if (opt[j].row == opt[k].row && opt[j].col > opt[k].col && opt[j].col < end_col) end_col = opt[j].col;
        // In the standard Yes/No layout, reserve five cells for the
        // marker, No and padding. The line can extend far past the word.
        // New Game's name prompt has a wider gap between the choices.
        if (n == 2 && k == 1 && opt[0].row == opt[1].row &&
            ram8(RAM_TEXT_WINDOW_KIND) == 7 &&
            ((opt[0].col == 4 && opt[1].col == 9) || (opening && ram8(0xCB) == 2)) &&
            end_col > opt[k].col + 5)
            end_col = opt[k].col + 5;
        if (opening) {
            opt[k].x = box_x + 6 * (opt[k].col + org_col) - 2;
            opt[k].y = box_y + 16 * (opt[k].row + org_row);
            opt[k].w = 6 * (end_col - opt[k].col);
            opt[k].h = 16;
        } else if (!text_cell_rect(opt[k].col + org_col, opt[k].row + org_row, end_col - opt[k].col,
                            &opt[k].x, &opt[k].y, &opt[k].w, &opt[k].h))
            return 0;
    }
    return n;
}

static int text_choice_poll(void) {
    // HD2: the window engine supports up to 32 marked choices.
    ChoiceOption opt[32];
    UiTarget regions[32];
    int opening = new_game_choice();
    int n = read_choice_options(opt, 32, opening);
    for (int k=0;k<n;k++) regions[k]=(UiTarget){opt[k].x,opt[k].y,opt[k].w,opt[k].h,k};
    // New Game rows already cover exactly one text cell, edge to edge.
    if (!opening) ui_list_fit(regions,n);
    ui_begin_dialog("text choice");
    guide_choice();
    // Both the sprite item lists and the background battle lists have
    // embedded fingers. Locate the graphic independently of the click rectangles.
    int kind=ram8(RAM_TEXT_WINDOW_KIND);
    if (kind==6 || kind==2)
        for (int k=0;k<n;k++) ui_list_hand_cell(opt[k].x+2,opt[k].y+(kind==6 ? 3 : 4));
    for (int k = 0; k < n; k++) ui_add_target(regions[k].x, regions[k].y, regions[k].w, regions[k].h, k);

    UiClick button = UI_CLICK_NONE;
    int clicked = ui_take_click(&button);
    if (button == UI_CLICK_RIGHT && clicked != -2) {
        cpu.pc = CHOICE_CANCEL;
        return 1;
    }
    if (clicked >= 0) {
        ram8_set(RAM_CHOICE_COL, opt[clicked].col);
        ram8_set(RAM_CHOICE_ROW, opt[clicked].row);
        ram8_set(RAM_CHOICE_INDEX, clicked);
        int info = button == UI_CLICK_MIDDLE && (ram8(RAM_CHOICE_FLAGS) & CHOICE_SELECT_EXITS);
        cpu.pc = info ? CHOICE_SELECT : CHOICE_CONFIRM;
        return 1;
    }
    int hover = ui_hover_moved();
    if (hover >= 0 && hover != ram8(RAM_CHOICE_INDEX)) {
        ram8_set(RAM_CHOICE_DCOL, opt[hover].col - ram8(RAM_CHOICE_COL));
        ram8_set(RAM_CHOICE_DROW, opt[hover].row - ram8(RAM_CHOICE_ROW));
        cpu.pc = CHOICE_MOVE;
        return 1;
    }
    return 0; // keyboard / pad input is handled by the original code
}

// ------------------------------------------------------------------ number prompt
// Hooked at the top of the prompt's per-frame loop (00:DD22, A 8-bit, X/Y 16-bit), where
// X = amount + 100 and Y = digit under the cursor (0 = tens, 1 = ones).
#define NUMBER_POLL 0xDD22
#define NUMBER_STEP 0xDD6D // adds RAM_NUMBER_STEP to digit Y, clamps to 1..max, redraws, loops
#define NUMBER_EXIT 0xDD95 // returns the amount (0 when RAM_NUMBER_STEP is nonzero = cancelled)
// The prompt prints the amount at text cell (6, 1) of its window (text script at 00:DDA6).
#define NUMBER_COL 6
#define NUMBER_ROW 1

static int number_prompt_poll(void) {
    if (cpu.d != 0) return 0; // the WRAM names below are direct-page variables
    int col = ram8(RAM_TEXT_ORG_COL) + ram8(RAM_TEXT_MARGIN_COL) + NUMBER_COL;
    int row = ram8(RAM_TEXT_ORG_ROW) + ram8(RAM_TEXT_MARGIN_ROW) + NUMBER_ROW;
    ui_begin_dialog("number prompt");
    guide_note(guide_with(GUIDE_AMOUNT,ram8(0x4e2)));
    for (int digit = 0; digit < 2; digit++) {
        int x, y, w, h;
        if (!text_cell_rect(col + digit, row, 1, &x, &y, &w, &h)) return 0;
        // Number cells have no arrow. Align the two six-pixel digit
        // targets with the number instead of the choice marker.
        ui_add_target(x + 2, y + 2, w, h, digit);
    }

    // what the original loop sets up before it reads the pad
    ram8_set(RAM_NUMBER_VALUE, (uint8_t)(cpu.x - 100));
    ram8_set(RAM_NUMBER_STEP, 0);

    UiClick button = UI_CLICK_NONE;
    int clicked = ui_take_click(&button);
    if (button == UI_CLICK_RIGHT && clicked != -2) {
        ram8_set(RAM_NUMBER_STEP, 1);
        cpu.pc = NUMBER_EXIT;
        return 1;
    }
    if (clicked >= 0) {
        cpu.pc = NUMBER_EXIT;
        return 1;
    }
    int hovered = ui_hovered_target();
    int wheel = ui_take_wheel(); // anywhere on screen: over a digit it steps that digit, else the cursor's
    if (wheel != 0) {
        if (hovered >= 0) cpu.y = hovered;
        if (wheel > 9) wheel = 9; // the step is a signed byte, times 10 for the tens digit
        if (wheel < -9) wheel = -9;
        ram8_set(RAM_NUMBER_STEP, (uint8_t)wheel);
        cpu.pc = NUMBER_STEP;
        return 1;
    }
    int hover = ui_hover_moved();
    if (hover >= 0 && hover != (int)cpu.y) {
        cpu.y = hover; // a zero step only moves the cursor
        cpu.pc = NUMBER_STEP;
        return 1;
    }
    return 0; // keyboard / pad input is handled by the original code
}

void text_engine_install(void) {
    hook_register(HOOK_KEY(0x00, CHOICE_POLL, 1, 0), text_choice_poll, "text choice prompt");
    hook_register(HOOK_KEY(0x00, NUMBER_POLL, 1, 0), number_prompt_poll, "number prompt");
}
