// HD8. Exercise the mouse hooks with the window layouts observed in-game.
// No ROM, saved game or renderer required.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "cpu.h"
#include "hooks.h"
#include "game/wram.h"
#include "ui/ui.h"

static int checked;
static void reset(void) {
    memset(g_wram, 0, sizeof g_wram);
    memset(&cpu, 0, sizeof cpu);
    ui_map_reset();
    ui_pointer_leave();
    ui_begin_targets(NULL);
}
static void hover(int x, int y, int id) {
    ui_mouse_move(x, y);
    assert(ui_hovered_target() == id);
    checked++;
}
static void press(HookFn fn, int x, int y, int id) {
    ui_mouse_move(x, y);
    ui_mouse_click(x, y, UI_CLICK_LEFT);
    int result = fn();
    assert(ui_hovered_target() == id);
    if (id >= 0) assert(result == 1 && cpu.pc == 0xE8E4 && ram8(RAM_CHOICE_INDEX) == id);
    else assert(result == 0);
    checked++;
}
static void vertical(HookFn text) {
    reset();
    ram8_set(RAM_TEXT_WINDOW_KIND, 2);
    ram8_set(RAM_TEXT_ORG_ROW, 3);
    ram8_set(RAM_TEXT_ORG_COL, 3);
    ram8_set(RAM_TEXT_MARGIN_COL, 1);
    ram8_set(RAM_TEXT_MARGIN_ROW, 1);
    ram8_set(RAM_CHOICE_COUNT, 7);
    ram8_set(RAM_CHOICE_MAXCOL, 12);
    for (int j = 0; j < 7; ++j) ram8_set(RAM_CHOICE_TABLE + 2*j, 1 + 2*j);
    for (int x=32;x<=96;x++) {
        for (int j = 0; j < 7; ++j)
            for (int line = 0; line < 13; ++line)
                press(text, x, 29 + 13*j + line, j);
    }
    puts("PASS Seven battle rows, all 13 pixels high across 65 columns at built-in alignment.");
}
static void shop(HookFn text) {
    reset();
    ram8_set(RAM_TEXT_WINDOW_KIND, 6);
    ram8_set(RAM_TEXT_ORG_COL, 12);
    ram8_set(RAM_TEXT_MARGIN_COL, 1);
    ram8_set(RAM_TEXT_MARGIN_ROW, 1);
    ram8_set(RAM_CHOICE_COUNT, 5);
    ram8_set(RAM_CHOICE_MAXCOL, 18);
    for (int j = 0; j < 5; ++j) ram8_set(RAM_CHOICE_TABLE + 2*j, 1 + 2*j);
    const unsigned char top[] = {48,16,0x0c,0x3c, 80,16,0,0x3d, 112,16,4,0x3d};
    memcpy(g_wram+0x180, top, sizeof top);
    ram8_set(0x308, 0xaa);
    for (int j = 0; j < 5; ++j) {
        int y = 36 + 16*j;
        press(text, 75, y, j);
        press(text, 198, y, j);
        press(text, 230, y, -1);
    }
    ram8_set(0x181, 8); // different row
    press(text, 75, 36, -1);
    ram8_set(0x181, 16);
    ram8_set(0x308, 0xa8); // unrelated small sprite
    press(text, 75, 36, -1);
    ram8_set(0x182, 0);
    ram8_set(0x183, 0x3d);
    ram8_set(0x180, 64);
    ram8_set(0x181, 8);
    ram8_set(0x308, 0xaa);
    press(text, 94, 44, 1);
    press(text, 46, 44, -1);
    puts("PASS Shop label and price, right margin, normal lists and unrelated sprites.");
}
static void prompts(HookFn text) {
    reset();
    ram8_set(RAM_TEXT_WINDOW_KIND, 7);
    ram8_set(RAM_TEXT_ORG_COL, 4);
    ram8_set(RAM_TEXT_ORG_ROW, 9);
    ram8_set(RAM_CHOICE_MAXCOL, 34);
    ram8_set(RAM_CHOICE_COUNT, 2);
    ram8_set(RAM_CHOICE_TABLE + 1, 4);
    ram8_set(RAM_CHOICE_TABLE + 3, 9);
    const unsigned char grid[] = {0,136,0,0x3c, 32,136,4,0x3c};
    memcpy(g_wram+0x280, grid, sizeof grid);
    for (int j = 1; j <= 2; ++j) {
        ram8_set(RAM_CHOICE_TABLE, j);
        ram8_set(RAM_CHOICE_TABLE + 2, j);
        int y = 159 + j*16;
        press(text, 64, y, 0);
        press(text, 90, y, 1);
        press(text, 106, y, -1);
        press(text, 209, y, -1);
    }
    HookFn number = hook_find(HOOK_KEY(0,0xDD22,1,0));
    assert(number);
    for (int x = 60; x < 72; ++x) {
        int digit = x < 66 ? 0 : 1;
        ui_mouse_move(x,175);
        ui_mouse_wheel(1);
        cpu.x = 103;
        cpu.y = 1 - digit;
        assert(number() && cpu.y == digit && cpu.pc == 0xDD6D);
        hover(x, 175, digit);
    }
    hover(59,175,-1);
    hover(72,175,-1);
    puts("PASS Both question rows, blank space and the tens/ones boundary.");
}
static void panel(int field) {
    reset();
    HookFn options = field ? hook_find(HOOK_KEY(6,0xBBF7,1,0)) : hook_find(HOOK_KEY(4,0xAE41,0,0));
    assert(options);
    options();
    for (int r = 0; r < 5; ++r) {
        int left = r < 3 ? 128 : 120;
        int y = (field ? 16 : 56) + 24*r;
        int width = r < 3 ? 32 : 48;
        for (int j = 0; j < 16; ++j)
            for (int x = 0; x < width; ++x)
                hover(left+x, y+j, 100+10*r+x/16);
        hover(left, y-1, -1);
        hover(left, y+16, -1);
    }
    printf("PASS %s Options buttons and gaps.\n",field ? "Battlefield" : "World-map");
}
static void header(void) {
    reset();
    HookFn menu = hook_find(HOOK_KEY(2,0xED39,1,0));
    assert(menu);
    cpu.s = 0x1f00;
    ram8_set(cpu.s+1, 0xe0);
    ram8_set(cpu.s+2, 0xc9);
    ram8_set(RAM_WIDGET_END, 2);
    ram8_set(RAM_WIDGET_KIND, 0xff);
    ram8_set(RAM_WIDGET_X, 96);
    ram8_set(RAM_WIDGET_Y, 52);
    ram8_set(RAM_WIDGET_KIND+1, 0x80);
    ram8_set(RAM_WIDGET_X+1, 88);
    ram8_set(RAM_WIDGET_Y+1, 38);
    menu();
    for (int x = 90; x < 166; ++x)
        for (int y = 36; y < 52; ++y) hover(x, y, 1);
    hover(100,52,-1);
    hover(100,54,0);
    hover(136,54,-1);
    ram8_set(cpu.s+1, 0);
    menu();
    hover(136,41,-1);
    puts("PASS Unit label, first member and unrelated windows.");
}
static void fan(void) {
    reset();
    HookFn draw = hook_find(HOOK_KEY(4,0xF4A6,1,0));
    assert(draw);
    for (int y = 0; y < 224; ++y) for (int x = 0; x < 256; ++x) {
        int card = x < 104 ? 0 : (x-96)/8;
        int inside = x >= 40 && x < 224 && y >= 16 && y < 144;
        ram8_set(0x07a2, 99);
        ui_mouse_move(x,y);
        assert(draw() == 0);
        assert(ram8(0x07a2) == (inside ? card : 99));
        ram8_set(0x07a2, 99);
        ui_mouse_click(x,y,UI_CLICK_LEFT);
        assert(draw() == inside);
        assert(ram8(0x07a2) == (inside ? card : 99));
        if (inside) assert(cpu.pc == 0xF4BD);
        assert(!ui_peek_click(NULL,NULL,NULL));
        checked += 2;
    }
    puts("PASS New Game deck hover and click at every pixel of the 256 x 224 picture.");
}
int main(void) {
    hooks_install_all();
    HookFn text = hook_find(HOOK_KEY(0,0xE8D9,1,0));
    assert(text);
    vertical(text);
    shop(text);
    prompts(text);
    panel(0);
    panel(1);
    header();
    fan();
    printf("PASS %d hook checks.\n",checked);
    return 0;
}
