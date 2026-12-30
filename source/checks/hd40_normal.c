// HD40 regular-story regression. Link against the normal Linux objects.
// No starting save, mods, debug calls, gameplay memory edits or game state injection.
// The stage and ending hooks observe CPU entries and always let the game continue.
// Each fresh process replays one fixed route. The independent cases vary sound
// gains and HD font initialization. Video composition is sampled, while every
// game tick and audio sample runs. This does not test the SDL device queue.
#ifdef NDEBUG
#error HD40 tests require assertions
#endif
#include "core/hooks.h"
#include "core/snes.h"
#include "core/wide.h"
#include "platform/platform.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/guide_page.h"
#include "game/wram.h"
#include "ui/ui.h"

extern void run_frame(void);
enum {
    A = 0x80,
    B = 0x8000,
    X = 0x40,
    Y = 0x4000,
    U = 0x800,
    D = 0x400,
    L = 0x200,
    R = 0x100,
    START = 0x1000,
    SELECT = 0x2000
};
static int frame, page, prev, stable, sample, wins, finale, story, credits;
static unsigned long long audio_frames;

#define BOSS 10
static const char *const labels[] = {
    "PLAY",      "TITLE_NEW",  "TITLE_BOTH", "EDIT",     "DETAIL", "COMMAND", "MEMBER",     "HEADER",
    "FOCUS",     "ENEMY",      "NEW_NAME",   "NAME_OK",  "RENAME", "WAIT",    "SKIP",       "INTRO",
    "WORLD",     "WORLD_MENU", "SAVE_MENU",  "SAVE",     "LOAD",   "OPTION",  "MAP_OPTION", "SEX",
    "QUESTION",  "FAN",        "EDITOR",     "PICKER",   "REMOVE", "LEADER",  "ERASE",      "ADD",
    "FORMATION", "PLACE",      "CLASS",      "CLASSES",  "REVIEW", "ROSTER",  "MAP_MENU",   "UNIT_TOWN",
    "CHOOSE",    "SUBCOMMAND", "TARGET",     "AIM_UNIT", "VIEW",   "CAMERA",  "DEPLOY",     "DEPLOYED",
    "COMBAT",    "OPEN_BAR",   "BAR",        "DECK",     "PLAN",   "TAROT",   "MAP_CARDS",  "TACTICS",
    "SHOP",      "ITEM_MENU",  "ITEMS",      "AMOUNT",   "LIST",   "YESNO",   "NEXT",       "CLOSE",
    "MESSAGE",   "TERRAIN",    "MUSIC",      "RESULTS",  "SPLASH"

};
static int val(int a) { return ram8(a); }
static int num(int a) { return (int16_t)ram16(a); }
static int mapx(int i) { return num(0x18af + i * 2) / 16; }
static int mapy(int i) { return num(0x18d9 + i * 2) / 16; }
static int tx(int i) { return num(0x1905 + i * 2) / 16; }
static int ty(int i) { return num(0x192d + i * 2) / 16; }
static int questions, saves, clicks, keys_played, card_count, peak, nonzero, music, effects, entries;
static unsigned seen_map, seen_combat, seen_win;
static unsigned long long magnitude;
static int boss_steps;
static const int scenes[] = {0xB97C, 0xBA7D, 0xBB1E, 0xBBBF, 0xBBEB, 0xBC12,
                             0xBC48, 0xBC7E, 0xBC9C, 0xBCCD, 0xBCFF, 0xBD24};
static unsigned cleared(void) {
    unsigned mask = 0;
    for (int i = 0; i < 29; i++)
        if (val(0x1723 + i))
            mask |= 1u << i;
    return mask;
}
static void inspect(void) {
    fprintf(stderr, "Failure near tick %d at %s in stage %d\n", frame, labels[page], val(0x15fc));
}
static void tick(int key, int raster) {
    int16_t samples[4096];
    int n;
    g_ppu_skip_render = !(raster || frame % 120 == 0);
    sample += !g_ppu_skip_render;
    keys_played += key != 0;
    g_joy[0] = key;
    run_frame();
    assert(!cpu.stp);
    while ((n = apu_take_samples(samples, 2048)) > 0) {
        audio_frames += n;
        for (int i = 0; i < 2 * n; i++) {
            int a = abs((int)samples[i]);
            nonzero += a != 0;
            magnitude += a;
            if (a > peak)
                peak = a;
        }
    }
    ui_end_frame();
    frame++;
    prev = page;
    page = guide_page(-1) & GUIDE_PAGE_MASK;
    assert(page >= 0 && page < GUIDE_PAGE_COUNT && page != GUIDE_LOAD);
    stable = page == prev ? stable + 1 : 1;
    if (stable == 1) {
        int st = val(0x15fc);
        if (st < 29) {
            if (page == GUIDE_PLAY)
                seen_map |= 1u << st;
            if (page == GUIDE_COMBAT)
                seen_combat |= 1u << st;
            if (st == 24 && page == GUIDE_OPEN_BAR && val(0xf93e) == 25 && boss_steps < 3) {
                static const int expected_boss[3] = {90, 82, 85};
                if (val(0x85a + 100) == expected_boss[boss_steps]) {
                    boss_steps++;
                    printf("Temple encounter %d at %d, class %d, leader HP %d, Warren LV %d\n", boss_steps,
                           frame, val(0x85a + 100), num(0x99a + 200), val(0xf148 + 10));
                }
            }
        }
        if (page == GUIDE_QUESTION && frame <= 82100)
            questions++;
        if (page == GUIDE_SAVE)
            saves++;
    }
}
static void click(int x, int y, int button) {
    clicks++;
    ui_mouse_move(x, y);
    if (button != 2)
        ui_mouse_click(x, y, button ? UI_CLICK_RIGHT : UI_CLICK_LEFT);
}
static void wait(int count) {
    while (count-- > 0)
        tick(0, 0);
}
static void send(int x, int y, int right, int n) {
    click(x, y, right);
    wait(n);
}
static void press(int key, int n) {
    tick(key, 0);
    wait(n - 1);
}
static int say_no;
static int pulse(void) {
    if (say_no && page == GUIDE_YESNO && val(0x26) == 0)
        return R;
    switch (page) {
    case GUIDE_BAR:
    case GUIDE_PLAN:
    case GUIDE_DECK:
    case GUIDE_TACTICS:
    case GUIDE_WORLD_MENU:
    case GUIDE_SAVE_MENU:
        return B;
    case GUIDE_YESNO:
    case GUIDE_SAVE:
    case GUIDE_MESSAGE:
    case GUIDE_NEXT:
    case GUIDE_CLOSE:
    case GUIDE_LIST:
    case GUIDE_TERRAIN:
        return A;
    default:
        return 0;
    }
}
static void progress(int limit, int pg, int stop_at) {
    for (int i = 0; i < limit; i++) {
        if (page == pg && stable >= stop_at)
            return;
        tick(i % 18 == 0 ? pulse() : 0, 0);
    }
}
static void jump(int st) {
    int x = val(0x446 + 2 * st) - 2, y = val(0x4a7 + 2 * st) - 4;
    assert(page == GUIDE_WORLD && val(0x17000 + st) == 1);
    entries++;
    send(x, y, 2, 24);
    send(x, y, 0, 10);
    progress(6000, GUIDE_PLAY, 24);
    assert(page == GUIDE_PLAY && val(0x15fc) == st);
}
static void army(void) {
    send(128, 100, 1, 90);
    send(112, 100, 0, 470);
    send(103, 117, 0, 80);
    send(30, 115, 0, 110);
    send(56, 54, 0, 110);
    press(A, 50);
    send(56, 72, 0, 110);
    press(A, 50);
    press(B, 100);
    send(103, 117, 0, 80);
    send(30, 175, 0, 110);
    send(24, 54, 0, 110);
    press(A, 50);
    send(24, 72, 0, 110);
    press(A, 50);
    press(B, 120);
    send(87, 117, 0, 80);
    send(30, 175, 0, 110);
    press(A, 80);
    send(56, 144, 0, 80);
    send(104, 71, 0, 100);
    send(24, 96, 0, 80);
    send(136, 56, 0, 100);
    send(24, 96, 0, 80);
    send(136, 88, 0, 160);
    press(A, 160);
    press(B, 380);
    press(B, 90);
    assert(page == GUIDE_WORLD && val(0xe8b) == 10 && val(0xe8c) == 47 && val(0xe8d) == 7 && val(0xe8e) == 9);
}
static int sign(int x) { return x < 0 ? -1 : x > 0; }
// Pan normally until the target is in view, then click its projected map point.
static int aim(int x, int y, int unit) {
    int sx, sy, ox = 0x7fff, oy = 0x7fff;
    for (int i = 0; i < 800; i++) {
        int cx = num(0x7c), cy = num(0x7e);
        int dx = x - cx - 128, dy = y - cy - 144;
        if (abs(dx) < 35)
            dx = 0;
        if (abs(dy) < 35)
            dy = 0;
        if (!dx && !dy)
            break;
        if (i % 40 == 0) {
            if (cx == ox && cy == oy)
                break;
            ox = cx;
            oy = cy;
        }
        ui_pan_x = sign(dx) * 256;
        ui_pan_y = sign(dy) * 256;
        tick(0, 0);
    }
    wait(16);
    tick(0, 1);
    if (unit >= 0) {
        sx = num(0x14ed + 2 * unit) + 8;
        sy = num(0x1517 + 2 * unit) + 8;
    } else if (!ppu_map_to_screen(x, y, 128, 112, &sx, &sy))
        return 0;
    if (sx < -65 || sx > 320 || sy < 6 || sy > 216)
        return 0;

    send(sx, sy, 0, 100);
    return 1;
}
static void deploy(int x, int y, int row) {
    if (!x) {
        x = mapx(BOSS);
        y = mapy(BOSS);
    }
    send(128, 100, 1, 90);
    send(86, 118, 0, 110);
    send(110, row ? row : 44, 0, 110);
    press(A, 110);
    press(A, 110);
    if (page != GUIDE_AIM_UNIT || !aim(x, y, -1)) {
        inspect();
        abort();
    }
    if (page == GUIDE_MAP_MENU)
        press(B, 60);
}
static int until(int pg, int delay, int limit) {
    for (int i = 0; i < limit; i++) {
        if (page == pg && stable >= delay)
            return 1;
        tick(0, 0);
    }
    return 0;
}
static int battlebar(void) {
    if (page == GUIDE_BAR)
        return 1;
    if (page != GUIDE_OPEN_BAR)
        return 0;
    press(A, 5);
    return until(GUIDE_BAR, 6, 900);
}
static void tactic(int option) {
    if (!battlebar()) {
        inspect();
        abort();
    }
    send(val(0x460) + 24, 118, 0, 30);
    if (page != GUIDE_PLAN) {
        inspect();
        abort();
    }
    for (int i = 0; i < 4 && val(0x26) != option; i++)
        press(D, 12);
    assert(val(0x26) == option);
    press(A, 25);
    assert(page == GUIDE_BAR);
}
static void card(int n) {
    card_count++;
    if (!battlebar()) {
        inspect();
        abort();
    }
    send(val(0x460) + 8, 118, 0, 30);
    if (page != GUIDE_DECK) {
        inspect();
        abort();
    }
    int j = 0;
    for (; j < 15 && val(0xdbe + j) != n; j++)
        ;
    assert(j < 15);
    while (j >= 7) {
        press(R, 24);
        j -= 7;
    }
    for (int i = 0; i < 20 && val(0x26) != j; i++)
        press(val(0x26) > j ? U : D, 14);
    assert(val(0x26) == j);
    press(A, 33);
    assert(page == GUIDE_TAROT);
    press(A, 6);
}
static int walk(int limit, int always) {
    int phase = val(0xca) == 7 ? 2 : 0;
    for (int i = 0; i < limit; i++) {
        if (page == GUIDE_WORLD && stable >= 20)
            return 1;
        if (val(0xca) != 7)
            phase = 0;
        if (page == GUIDE_OPEN_BAR && stable >= 5 && (always || !phase))
            return 2;
        tick(i % 18 == 0 ? pulse() : 0, 0);
    }
    return 0;
}
static void option(int n) {
    for (int i = 0; i < 32 && val(0x26) != n; i++)
        press(val(0x26) > n ? U : D, 14);
    if (val(0x26) != n) {
        inspect();
        abort();
    }
}
static void buy(int item, int count) {
    assert(page == GUIDE_SHOP);
    option(item);
    press(A, 100);
    assert(page == GUIDE_AMOUNT);
    for (int i = 1; i < count; i++)
        press(D, 11);
    assert(num(2) == count);
    press(A, 96);
    press(A, 120);
    press(A, 120);
    assert(page == GUIDE_YESNO);
    press(A, 110);
}
static void visitshop(void) {
    buy(3, 14);
    buy(2, 4);
    buy(1, 8);
    press(B, 80);
    press(B, 60);
}
// Sell items in original slot order using the on-map Items and Sell commands.
static void sell_all(void) {
    assert(page == GUIDE_PLAY);
    send(128, 100, 1, 70);
    send(101, 118, 0, 90);
    send(119, 118, 0, 80);
    assert(page == GUIDE_ITEMS);
    int sheet = 0;
    for (int i = 0; i < 14; i++) {
        int count = val(0x157f + i * 2);
        if (count == 0)
            continue;
        if (i / 7 != sheet) {
            press(R, 32);
            sheet++;
        }
        option(i % 7);
        press(A, 110);
        assert(page == GUIDE_AMOUNT);
        for (int n = 1; n < count; n++)
            press(D, 11);
        assert(num(2) == count);
        press(A, 110);
        press(A, 110);
        press(A, 110);
        assert(page == GUIDE_ITEMS && val(0x157f + i * 2) == 0);
    }
    press(B, 60);
    press(B, 60);
    press(B, 60);
    assert(page == GUIDE_PLAY);
}
// A new enemy roster appears immediately after each temple victory.
static void next_boss(int cls, int limit) {
    for (int i = 0; i < limit; i++) {
        if (page == GUIDE_OPEN_BAR && stable >= 5 && (val(0xf93e) != 25 || val(0x85a + 100) == cls))
            return;
        if (page == GUIDE_WORLD || page == GUIDE_RESULTS || page == GUIDE_LOAD)
            return;
        tick(i % 18 == 0 ? pulse() : 0, 0);
    }
}
// Three consecutive encounters start at Shalina. Keep multiple Worlds for
// enemy spells and Emperors for extra actions, with Hanged Man and Fool.
// For the final encounters prioritize healing, extra turns and two spell shields.
static int final_card_value(int id, int index) {
    int copies = 0;
    for (int i = 0; i < index; ++i)
        copies += val(0xdbe + i) == id;
    switch (id) {
    case 21:
        return copies < 2 ? 160 : 3;
    case 20:
        return copies < 1 ? 145 : copies < 2 ? 82 : 2;
    case 11:
        return copies < 2 ? 120 : 68;
    case 3:
        return copies < 4 ? 125 : 75;
    case 19:
        return copies == 0 ? 130 : 116;
    case 7:
        return copies == 0 ? 82 : 15;
    case 16:
        return copies == 0 ? 87 : 35;
    case 2:
        return copies < 3 ? 119 : 92;
    case 6:
        return 61;
    case 10:
    case 0:
    case 14:
    case 8:
        return 99;
    case 4:
        return 46;
    default:
        return 8;
    }
}
static int inventory(int id) {
    for (int i = 0; i < 100; i++)
        if (val(0x157e + i * 2) == id && val(0x157f + i * 2))
            return i;
    return -1;
}
static void useitems(void) {
    if (page == GUIDE_PLAY) {
        send(128, 100, 1, 80);
        send(101, 118, 0, 90);
        send(88, 117, 0, 90);
    }
    if (page != GUIDE_ITEMS) {
        inspect();
        abort();
    }
}
// Use purchased Jokers, keeping the strongest cards through the game discard menu.
static void draw(int count, int delay, int close) {
    useitems();
    int slot = inventory(172);
    assert(slot >= 0 && slot < 7);
    option(slot);
    for (int j = 0; j < count; j++) {
        if (val(0xdbe + 14) != 255 || inventory(172) < 0)
            break;
        if (inventory(172) != slot) {
            slot = inventory(172);
            assert(slot < 7);
            option(slot);
        }
        int prev = val(0x157f + slot * 2);
        wait(delay);
        press(A, 50);
        if (until(GUIDE_MESSAGE, 8, 260))
            press(A, 30);
        if (!until(GUIDE_YESNO, 10, 1500)) {
            inspect();
            abort();
        }
        press(A, 40);
        if (page == GUIDE_YESNO || val(0xdbe + 13) != 255) {
            if (until(GUIDE_YESNO, 10, 95)) {
                static const int value[22] = {60, 36, 58, 99, 54, 2,  50, 45, 60, 4,  65,
                                              98, 12, 6,  43, 88, 89, 9,  3,  55, 95, 85};
                int worst = 0, vmin = 999;
                for (int z = 0; z < 14; z++) {
                    int c = val(0xdbe + z);
                    assert(c < 22);
                    int v = value[c];
                    if (z > 0 && c == val(0xdbe + z - 1) && c != 3 && c != 0 && c != 8 && c != 15 && c != 10)
                        v /= 3;
                    if (val(0x15fc) == 24 || (val(0x15fc) == 23 && val(0x1723 + 23)))
                        v = final_card_value(c, z);
                    if (v < vmin) {
                        worst = z;
                        vmin = v;
                    }
                }
                press(A, 110);
                assert(page == GUIDE_MESSAGE);
                press(A, 110);
                assert(page == GUIDE_ITEMS);
                if (worst >= 7) {
                    press(R, 42);
                    worst -= 7;
                }
                option(worst);
                press(A, 110);
                assert(page == GUIDE_YESNO);
                press(A, 110);
                assert(page == GUIDE_MESSAGE);
                press(A, 40);
            }
        }
        if (!until(GUIDE_ITEMS, 8, 450)) {
            inspect();
            abort();
        }
        assert(val(0x157f + slot * 2) == prev - 1);
    }
    if (close) {
        press(B, 60);
        press(B, 60);
        press(B, 60);
        assert(page == GUIDE_PLAY);
    }
}
// On arrival at a waypoint, select the flying party and order it to enemy HQ.
static void reach(int x, int y) {
    for (int i = 0; i < 8500; i++) {
        if (page == GUIDE_OPEN_BAR || page == GUIDE_WORLD)
            return;
        if (page == GUIDE_PLAY && stable >= 10 && ty(1) >= 0 && tx(1) == 2047) {
            if (!aim(mapx(1), mapy(1), 1))
                return;
            if (page == GUIDE_UNIT_TOWN)
                send(118, 121, 0, 60);
            if (page == GUIDE_PLAY || page == GUIDE_MESSAGE || page == GUIDE_WAIT)
                continue;
            if (page != GUIDE_CHOOSE && page != GUIDE_SUBCOMMAND && page != GUIDE_COMMAND &&
                page != GUIDE_MEMBER) {
                inspect();
                return;
            }
            int j = 5;
            if (val(0x4b2 + j) != 0) {
                inspect();
                return;
            }
            send(val(0x426 + j) + 8, val(0x446 + j) + 8, 0, 50);
            if (page != GUIDE_TERRAIN) {
                inspect();
                return;
            }
            press(A, 28);
            if (page != GUIDE_TARGET) {
                inspect();
                return;
            }
            if (!x) {
                x = mapx(10);
                y = mapy(10);
            }
            if (!aim(x, y, -1)) {
                inspect();
                return;
            }

            return;
        }
        tick(i % 18 == 0 ? pulse() : 0, 0);
    }
    inspect();
}
// Play cards by id as long as the encounter permits another action.
static int combos(const char *p) {
    while (*p) {
        char *end;
        unsigned n = strtoul(p, &end, 10);
        if (end == p || n >= 22) {
            printf("bad card: %s\n", p);
            return 0;
        }
        p = *end == ',' ? end + 1 : end;
        for (int i = 0; i < 1600 && page != GUIDE_BAR; i++) {
            if (page == GUIDE_PLAY || page == GUIDE_WORLD || page == GUIDE_RESULTS || page == GUIDE_MESSAGE ||
                page == GUIDE_NEXT)
                break;
            tick(page == GUIDE_OPEN_BAR && stable >= 3 && i % 8 == 0 ? A : 0, 0);
        }
        if (page != GUIDE_BAR) {
            return 0;
        }
        wait(6);
        card(n);
        wait(250);
    }
    return 1;
}
static void revisit(int st) {
    int x = val(0x446 + 2 * st) - 2, y = val(0x4a7 + 2 * st) - 4;
    assert(page == GUIDE_WORLD && val(0x17000 + st) == 2);
    send(x, y, 2, 24);
    send(x, y, 0, 10);
    progress(3600, GUIDE_PLAY, 24);
}
static int campaign_event(void) {
    switch (cpu.pc) {
    case 0xa4d5:
        printf("won %02d at %d\n", val(0x15fc), frame);
        assert(val(0x15fc) < 29);
        seen_win |= 1u << val(0x15fc);
        wins++;
        break;
    case 0xc776:
        finale = frame;
        break;
    case 0xc132:
        if (finale)
            story = cpu.x;
        break;
    case 0xc832:
        credits = frame;
        break;
    }
    return 0;
}
static void observe(int pc) {
    for (int k = 0; k < 4; k++) {
        unsigned id = HOOK_KEY(5, pc, k & 1, k >> 1);
        if (!hook_find(id))
            hook_register(id, campaign_event, "HD40 campaign observation");
    }
}
static void endgame(int limit) {
    for (int i = 0; i < limit && page != GUIDE_RESULTS; i++) {
        tick(i % 20 == 0 ? A : 0, 0);
        if (i % 2500 == 0)
            printf("end frame=%d stage=%d page=%s finale=%d story=%04x ending=%d credits=%d\n", frame,
                   val(0x15fc), labels[page], finale, story, val(0x1668), credits);
    }
    printf("finished frame=%d stage=%d page=%s finale=%d story=%04x ending=%d credits=%d\n", frame,
           val(0x15fc), labels[page], finale, story, val(0x1668), credits);
}

// Cross snowy mountains until a natural encounter interrupts movement.
static void mountain_route(void) {
    static const int route[][2] = {{926, 774}, {610, 849}, {957, 828}, {688, 765}, {810, 920}, {694, 716},
                                   {996, 867}, {620, 844}, {967, 775}, {610, 849}, {957, 828}, {688, 765},
                                   {810, 920}, {694, 716}, {996, 867}, {620, 844}, {967, 775}, {610, 849},
                                   {957, 828}, {688, 765}, {810, 920}, {694, 716}, {996, 867}, {620, 844}};
    for (size_t i = 0; i < sizeof route / sizeof *route && page != GUIDE_OPEN_BAR; i++)
        reach(route[i][0], route[i][1]);
}

// Cross snowy mountains until a natural encounter interrupts movement.
static void east_route(void) {
    static const int route[][2] = {{966, 813}, {610, 844}, {994, 850}, {689, 734}, {952, 868}, {681, 747},
                                   {871, 817}, {620, 876}, {957, 767}, {699, 832}, {963, 873}, {658, 826}};
    for (size_t i = 0; i < sizeof route / sizeof *route && page != GUIDE_OPEN_BAR; i++)
        reach(route[i][0], route[i][1]);
}

// Cross snowy mountains until a natural encounter interrupts movement.
static void west_route(void) {
    static const int route[][2] = {{611, 843}, {937, 817}, {678, 758}, {923, 882}, {618, 845},
                                   {959, 751}, {651, 813}, {954, 867}, {681, 748}, {971, 810},
                                   {630, 831}, {950, 766}, {657, 844}, {908, 822}};
    for (size_t i = 0; i < sizeof route / sizeof *route && page != GUIDE_OPEN_BAR; i++)
        reach(route[i][0], route[i][1]);
}
int __wrap_headless_run(const Options *o) {
    assert(!o->load_state && o->no_mods && o->no_sram && !o->npokes && !o->ncalls && !o->nss && o->nclicks);
    setbuf(stdout, NULL);
    int test_no = getenv("CASE") ? atoi(getenv("CASE")) : 0;
    assert(test_no >= 0 && test_no < 50);
    music = ((test_no / 5) % 5) * 25;
    effects = (test_no % 5) * 25;
    assert((test_no / 25) == o->hd_font);
    printf("BEGIN case=%d music=%d effects=%d hd_font=%d\n", test_no, music, effects, o->hd_font);
    observe(0xa4d5);
    observe(0xc776);
    observe(0xc132);
    observe(0xc832);
    apu_playback(1, music, effects);
    // Click through New Game and the tutorial with tools/stage_route.hd_tutorial().
    for (; frame < 82100;) {
        for (int i = 0; i < o->nclicks; i++)
            if (o->clicks[i].f == frame)
                click(o->clicks[i].x, o->clicks[i].y, o->clicks[i].r);
        tick(0, frame == 81999);
    }
    assert(questions == 6 && saves && cleared() == 1 && page == GUIDE_WORLD);
    // Widescreen presentation after the tutorial. Coordinates are game-space pixels.
    wide_capture = 1;
    ui_change_margin(71);
    wait(20);
    // Transfer two wizards to Warren's party using Edit Units.
    army();
    // Select unlocked stage 1.
    jump(1);
    wait(20);
    deploy(0, 0, 0);
    walk(18000, 0);
    tactic(2);
    card(4);
    progress(2950, -1, 8);
    walk(18000, 0);
    progress(14000, GUIDE_WORLD, 20);
    wait(20);
    // Select unlocked stage 2.
    jump(2);
    wait(20);
    deploy(244, 320, 0);
    wait(1130);
    progress(2200, -1, 8);
    wait(20);
    assert(aim(mapx(1), mapy(1), 1));
    send(118, 121, 0, 100);
    send(143, 118, 0, 110);
    wait(20);
    visitshop();
    send(128, 100, 1, 80);
    send(101, 118, 0, 90);
    press(A, 100);
    wait(20);
    press(A, 130);
    press(A, 100);
    press(A, 110);
    send(104, 76, 0, 110);
    press(A, 110);
    press(A, 120);
    wait(20);
    press(A, 130);
    press(A, 130);
    press(B, 90);
    press(B, 90);
    press(B, 60);
    press(B, 60);
    wait(20);
    send(134, 108, 0, 60);
    send(118, 121, 0, 70);
    send(94, 117, 0, 85);
    press(A, 70);
    wait(20);
    assert(aim(132, 416, -1));
    walk(18000, 0);
    wait(20);
    progress(8100, -1, 8);
    wait(18);
    walk(600, 1);
    wait(20);
    // Select unlocked stage 3.
    jump(3);
    wait(20);
    deploy(172, 226, 0);
    wait(2100);
    progress(740, -1, 8);
    assert(aim(mapx(1), mapy(1), 1));
    send(111, 118, 0, 65);
    press(A, 40);
    assert(aim(148, 448, -1));
    walk(18000, 0);
    wait(20);
    card(19);
    progress(5400, GUIDE_WORLD, 20);
    wait(20);
    // Select unlocked stage 6.
    jump(6);
    wait(20);
    deploy(358, 270, 0);
    wait(1470);
    progress(525, -1, 8);
    assert(aim(mapx(1), mapy(1), 1));
    send(111, 118, 0, 65);
    press(A, 40);
    assert(aim(196, 272, -1));
    say_no = !say_no;
    walk(4600, 0);
    say_no = !say_no;
    wait(20);
    card(3);
    progress(405, -1, 8);
    walk(900, 1);
    card(0);
    progress(400, -1, 8);
    walk(900, 1);
    card(2);
    progress(2300, -1, 8);
    wait(20);
    progress(4500, GUIDE_WORLD, 20);
    wait(20);
    // Select unlocked stage 7.
    jump(7);
    wait(20);
    draw(6, 0, 1);
    wait(20);
    deploy(292, 248, 0);
    wait(1500);
    progress(660, -1, 8);
    assert(aim(mapx(1), mapy(1), 1));
    send(111, 118, 0, 65);
    press(A, 40);
    assert(aim(500, 160, -1));
    say_no = !say_no;
    walk(5100, 0);
    say_no = !say_no;
    wait(20);
    card(0);
    progress(330, -1, 8);
    walk(500, 1);
    card(0);
    progress(340, -1, 8);
    walk(500, 1);
    card(19);
    progress(1100, -1, 8);
    wait(20);
    progress(4500, GUIDE_WORLD, 20);
    wait(20);
    // Select unlocked stage 9.
    jump(9);
    wait(20);
    draw(6, 0, 1);
    wait(20);
    deploy(472, 122, 0);
    reach(0, 0);
    say_no = !say_no;
    walk(5400, 0);
    say_no = !say_no;
    wait(20);
    card(20);
    progress(450, -1, 8);
    walk(650, 1);
    card(11);
    progress(400, -1, 8);
    walk(650, 1);
    card(3);
    progress(6400, GUIDE_WORLD, 20);
    wait(20);
    // Revisit cleared stage 2 through the world map.
    revisit(2);
    wait(20);
    deploy(244, 320, 0);
    wait(2900);
    wait(21);
    press(B, 60);
    progress(2500, -1, 8);
    assert(aim(mapx(1), mapy(1), 1));
    send(118, 121, 0, 60);
    send(143, 118, 0, 90);
    wait(21);
    buy(3, 24);
    press(B, 80);
    press(B, 60);
    send(128, 100, 1, 60);
    send(174, 118, 0, 100);
    wait(1);
    press(A, 100);
    progress(1700, -1, 8);
    wait(20);
    // Select unlocked stage 10.
    jump(10);
    wait(20);
    draw(8, 0, 1);
    wait(20);
    deploy(131, 480, 0);
    progress(2874, -1, 8);
    reach(0, 0);
    say_no = !say_no;
    walk(5600, 0);
    say_no = !say_no;
    wait(14);
    card(20);
    progress(420, -1, 8);
    walk(670, 1);
    card(19);
    progress(370, -1, 8);
    walk(650, 1);
    card(19);
    progress(370, -1, 8);
    walk(650, 1);
    card(0);
    wait(11);
    progress(4800, GUIDE_WORLD, 20);
    wait(20);
    // Select unlocked stage 14.
    jump(14);
    wait(20);
    deploy(228, 645, 0);
    reach(0, 0);
    say_no = !say_no;
    walk(6500, 0);
    say_no = !say_no;
    wait(20);
    progress(2400, -1, 8);
    say_no = !say_no;
    walk(4200, 0);
    say_no = !say_no;
    wait(20);
    card(21);
    progress(330, -1, 8);
    walk(680, 1);
    card(4);
    progress(330, -1, 8);
    walk(650, 1);
    card(3);
    progress(370, -1, 8);
    walk(600, 1);
    card(14);
    progress(5300, GUIDE_WORLD, 20);
    wait(20);
    progress(3000, GUIDE_WORLD, 20);
    wait(20);
    // Select unlocked stage 16.
    jump(16);
    wait(20);
    draw(14, 0, 1);
    wait(20);
    deploy(697, 424, 0);
    reach(0, 0);
    say_no = !say_no;
    walk(5000, 0);
    say_no = !say_no;
    wait(20);
    card(21);
    progress(360, -1, 8);
    walk(650, 1);
    card(20);
    progress(440, -1, 8);
    walk(700, 1);
    card(11);
    progress(410, -1, 8);
    walk(650, 1);
    card(15);
    progress(390, -1, 8);
    walk(650, 1);
    card(8);
    progress(330, -1, 8);
    walk(650, 1);
    send(128, 33, 2, 20);
    card(8);
    progress(330, -1, 8);
    walk(650, 1);
    card(10);
    progress(330, -1, 8);
    walk(650, 1);
    card(10);
    progress(5400, GUIDE_WORLD, 20);
    wait(20);
    // Revisit cleared stage 2 through the world map.
    revisit(2);
    wait(20);
    deploy(244, 320, 0);
    wait(2900);
    wait(20);
    press(B, 60);
    progress(2500, -1, 8);
    assert(aim(mapx(1), mapy(1), 1));
    send(118, 121, 0, 60);
    send(143, 118, 0, 90);
    wait(20);
    buy(3, 20);
    press(B, 80);
    press(B, 60);
    send(128, 100, 1, 60);
    send(174, 118, 0, 100);
    wait(1);
    press(A, 100);
    progress(1700, -1, 8);
    wait(13);
    // Select unlocked stage 17.
    jump(17);
    wait(20);
    draw(8, 0, 1);
    wait(20);
    draw(6, 0, 1);
    wait(20);
    draw(6, 0, 1);
    wait(26);
    deploy(262, 142, 0);
    reach(0, 0);
    say_no = !say_no;
    walk(6200, 0);
    say_no = !say_no;
    wait(20);
    combos("16,11,10,10,10,10,10,10,0,0,15,15,3");
    wait(22);
    progress(3600, GUIDE_WORLD, 20);
    wait(20);
    // Select unlocked stage 18.
    jump(18);
    wait(20);
    deploy(612, 344, 0);
    wait(1250);
    progress(1740, -1, 8);
    wait(20);
    send(128, 100, 1, 70);
    send(101, 118, 0, 90);
    send(119, 118, 0, 80);
    wait(1);
    wait(20);
    press(D, 14);
    press(D, 14);
    press(D, 14);
    press(D, 14);
    press(A, 110);
    press(A, 110);
    wait(1);
    press(A, 110);
    wait(1);
    press(A, 110);
    wait(20);
    press(B, 60);
    press(B, 60);
    press(B, 60);
    assert(aim(mapx(1), mapy(1), 1));
    send(118, 121, 0, 60);
    send(143, 118, 0, 90);
    wait(21);
    buy(3, 13);
    press(B, 80);
    press(B, 60);
    wait(20);
    draw(12, 0, 1);
    wait(20);
    draw(5, 0, 1);
    wait(20);
    assert(aim(mapx(1), mapy(1), 1));
    send(118, 121, 0, 60);
    send(102, 118, 0, 65);
    press(A, 40);
    assert(aim(520, 100, -1));
    reach(0, 0);
    say_no = !say_no;
    walk(5400, 0);
    say_no = !say_no;
    wait(20);
    combos("21,20,11,19,10,15,15,0,8");
    progress(4300, GUIDE_WORLD, 20);
    wait(20);
    wait(1);
    // Select unlocked stage 4.
    jump(4);
    wait(20);
    wait(20);
    deploy(372, 357, 0);
    reach(0, 0);
    say_no = !say_no;
    walk(4600, 0);
    say_no = !say_no;
    wait(3219);
    progress(6400, GUIDE_WORLD, 20);
    wait(20);
    // Select unlocked stage 8.
    jump(8);
    wait(20);
    deploy(625, 601, 0);
    reach(0, 0);
    say_no = !say_no;
    walk(6000, 0);
    say_no = !say_no;
    wait(20);
    combos("4,0,3");
    progress(6700, GUIDE_WORLD, 20);
    wait(20);
    // Select unlocked stage 5.
    jump(5);
    wait(20);
    wait(20);
    deploy(105, 190, 0);
    reach(0, 0);
    say_no = !say_no;
    walk(6400, 0);
    say_no = !say_no;
    progress(5800, GUIDE_WORLD, 20);
    wait(20);
    // Revisit cleared stage 2 through the world map.
    revisit(2);
    wait(20);
    deploy(244, 320, 0);
    wait(2900);
    wait(20);
    press(B, 60);
    progress(2500, -1, 8);
    assert(aim(mapx(1), mapy(1), 1));
    send(118, 121, 0, 60);
    send(143, 118, 0, 90);
    wait(20);
    buy(3, 21);
    press(B, 80);
    press(B, 60);
    send(128, 100, 1, 60);
    send(174, 118, 0, 100);
    wait(1);
    press(A, 100);
    progress(1700, -1, 8);
    wait(20);
    // Select unlocked stage 20.
    jump(20);
    wait(20);
    draw(14, 0, 1);
    wait(20);
    deploy(286, 183, 0);
    reach(0, 0);
    say_no = !say_no;
    walk(6200, 0);
    say_no = !say_no;
    wait(20);
    combos("20,11,14,10,16,3,19,15,3,2");
    progress(4300, GUIDE_WORLD, 20);
    wait(20);
    // Revisit cleared stage 2 through the world map.
    revisit(2);
    wait(20);
    deploy(244, 320, 0);
    wait(2941);
    wait(20);
    press(B, 60);
    progress(2500, -1, 8);
    assert(aim(mapx(1), mapy(1), 1));
    send(118, 121, 0, 60);
    send(143, 118, 0, 90);
    wait(20);
    buy(3, 10);
    press(B, 80);
    press(B, 60);
    send(128, 100, 1, 60);
    send(174, 118, 0, 100);
    wait(1);
    press(A, 100);
    progress(1700, -1, 8);
    wait(20);
    // Select unlocked stage 22.
    jump(22);
    wait(20);
    draw(15, 0, 1);
    wait(20);
    deploy(526, 307, 0);
    reach(0, 0);
    say_no = !say_no;
    walk(7900, 0);
    say_no = !say_no;
    wait(20);
    combos("21,20,10,10,14,0,0,0,2,6");
    progress(2700, -1, 8);
    wait(78);
    progress(5200, GUIDE_WORLD, 20);
    wait(20);
    // Revisit cleared stage 2 through the world map.
    revisit(2);
    wait(20);
    deploy(244, 320, 0);
    wait(2900);
    wait(20);
    press(B, 60);
    progress(2500, -1, 8);
    wait(20);
    send(128, 100, 1, 70);
    send(101, 118, 0, 90);
    send(119, 118, 0, 80);
    wait(1);
    wait(20);
    press(A, 110);
    press(A, 110);
    press(A, 110);
    press(A, 110);
    wait(20);
    press(B, 60);
    press(B, 60);
    press(B, 60);
    assert(aim(mapx(1), mapy(1), 1));
    send(118, 121, 0, 60);
    send(143, 118, 0, 90);
    wait(20);
    buy(3, 15);
    press(B, 80);
    press(B, 60);
    send(128, 100, 1, 60);
    send(174, 118, 0, 100);
    wait(1);
    press(A, 100);
    progress(1700, -1, 8);
    wait(20);
    // Select unlocked stage 23.
    jump(23);
    wait(20);
    draw(13, 0, 1);
    wait(20);
    draw(4, 0, 1);
    wait(20);
    deploy(487, 287, 0);
    reach(0, 0);
    say_no = !say_no;
    walk(7800, 0);
    say_no = !say_no;
    wait(20);
    combos("21,20,11,8,8,14");
    progress(2000, -1, 8);
    combos("3,15,3,3,2");
    progress(6600, GUIDE_WORLD, 20);
    wait(20);
    // Revisit cleared stage 22 through the world map.
    revisit(22);
    wait(1028);
    deploy(712, 912, 0);
    wait(1600);
    press(B, 60);
    progress(2200, -1, 8);
    wait(20);
    reach(824, 888);
    progress(1680, -1, 8);
    wait(20);
    reach(904, 832);
    progress(1720, -1, 8);
    wait(20);
    reach(712, 816);
    progress(1920, -1, 8);
    wait(20);
    reach(736, 776);
    progress(1680, -1, 8);
    wait(20);
    reach(360, 504);
    reach(976, 408);
    reach(976, 64);
    reach(712, 136);
    reach(256, 48);
    progress(3700, -1, 8);
    wait(20);
    sell_all();
    send(128, 100, 1, 60);
    send(174, 118, 0, 100);
    wait(1);
    press(A, 100);
    progress(1700, -1, 8);
    wait(20);
    // Revisit cleared stage 22 through the world map.
    revisit(22);
    wait(20);
    deploy(658, 904, 0);
    wait(740);
    press(B, 60);
    mountain_route();
    send(128, 33, 2, 4);
    progress(1900, -1, 8);
    progress(1900, -1, 8);
    send(128, 33, 2, 17);
    reach(604, 744);
    progress(3600, -1, 8);
    send(128, 33, 2, 4);
    progress(1080, -1, 8);
    east_route();
    send(128, 33, 2, 4);
    progress(1900, -1, 8);
    progress(1900, -1, 8);
    send(128, 33, 2, 15);
    reach(604, 744);
    progress(3600, -1, 8);
    send(128, 33, 2, 4);
    progress(1080, -1, 8);
    east_route();
    send(128, 33, 2, 4);
    progress(1900, -1, 8);
    progress(1900, -1, 8);
    send(128, 33, 2, 11);
    west_route();
    send(128, 33, 2, 4);
    progress(1900, -1, 8);
    progress(1900, -1, 8);
    send(128, 33, 2, 10);
    reach(604, 744);
    progress(2640, -1, 8);
    east_route();
    send(128, 33, 2, 4);
    progress(1900, -1, 8);
    progress(1900, -1, 8);
    send(128, 33, 2, 17);
    west_route();
    send(128, 33, 2, 4);
    progress(1900, -1, 8);
    progress(1900, -1, 8);
    send(128, 33, 2, 7);
    send(128, 100, 1, 60);
    send(174, 118, 0, 100);
    wait(1);
    press(A, 100);
    progress(1700, -1, 8);
    wait(20);
    // Revisit cleared stage 22 through the world map.
    revisit(22);
    wait(20);
    deploy(658, 904, 0);
    wait(740);
    press(B, 60);
    mountain_route();
    send(128, 33, 2, 4);
    progress(1900, -1, 8);
    progress(1900, -1, 8);
    send(128, 33, 2, 3);
    send(128, 100, 1, 60);
    send(174, 118, 0, 100);
    wait(1);
    press(A, 100);
    progress(1700, -1, 8);
    wait(20);
    // Revisit cleared stage 23 through the world map.
    revisit(23);
    wait(20);
    deploy(544, 400, 0);
    wait(2200);
    press(B, 60);
    progress(2600, -1, 8);
    wait(20);
    progress(1300, -1, 8);
    wait(20);
    reach(936, 336);
    progress(3400, -1, 8);
    wait(20);
    reach(910, 321);
    progress(1150, -1, 8);
    wait(20);
    sell_all();
    wait(20);
    reach(812, 288);
    progress(1840, -1, 8);
    wait(20);
    assert(aim(mapx(1), mapy(1), 1));
    send(118, 121, 0, 60);
    send(143, 118, 0, 90); // Spend proceeds from recovered treasure on Jokers and one Sunshine.
    buy(3, 81);
    buy(4, 1);
    press(B, 80);
    press(B, 60);
    send(128, 100, 1, 60);
    send(174, 118, 0, 100);
    wait(1);
    press(A, 100);
    progress(1700, -1, 8);
    wait(20);
    // Select unlocked stage 24.
    jump(24);
    wait(20);
    draw(81, 0, 1);
    wait(8);
    deploy(359, 442, 0);
    reach(0, 0);
    progress(2200, -1, 8);
    wait(20);
    send(128, 100, 1, 70);
    send(101, 118, 0, 90);
    send(88, 117, 0, 80);
    press(U, 14);
    press(U, 14);
    press(U, 14);
    press(U, 14);
    press(A, 120);
    press(B, 60);
    press(B, 60);
    press(B, 60);
    say_no = !say_no;
    walk(4200, 0);
    say_no = !say_no;
    send(128, 33, 2, 4); // Prince. Block spells and use Judgment against the undead.
    combos("21,19");
    next_boss(82, 7000);
    assert(page == GUIDE_OPEN_BAR && val(0xf93e) == 25 && val(0x85a + 100) == 82);
    send(128, 33, 2, 4); // Wise Man. Remove escorts and grant extra actions with Emperor.
    combos("21,11,20,3");
    progress(1450, -1, 8);
    combos("3");
    next_boss(85, 8400);
    assert(page == GUIDE_OPEN_BAR && val(0xf93e) == 25 && val(0x85a + 100) == 85);
    send(128, 33, 2, 4); // Diablo. Change tactics, use three heals, Hanged Man and three Emperors.
    tactic(3);
    combos("2,2,2,11,3,3,3");
    progress(5700, -1, 8);
    send(128, 33, 2, 4);
    endgame(60000);
    const unsigned expected = 0x1D747FF;
    printf("COUNTS ticks=%d raster=%d samples=%llu peak=%d nonzero=%d keys=%d mouse=%d cards=%d entries=%d "
           "saves=%d wins=%d maps=%08x combat=%08x observed=%08x cleared=%08x\n",
           frame, sample, audio_frames, peak, nonzero, keys_played, clicks, card_count, entries, saves, wins,
           seen_map, seen_combat, seen_win, cleared());
    assert(cleared() == expected);
    assert(seen_win == expected && wins == entries + 1);
    assert((seen_map & expected) == expected && (seen_combat & expected) == expected);
    assert(audio_frames > frame * 450ULL);
    assert((peak == 0 && nonzero == 0) == (!music && !effects));

    int ending = val(0x1668);
    assert(boss_steps == 3);
    assert(finale > 0 && credits > finale && ending < 12 && story == scenes[ending]);
    assert(page == GUIDE_RESULTS && credits < frame);
    printf("DONE %d music=%d effects=%d hd_font=%d frames=%d samples=%llu peak=%d magnitude=%llu ending=%d "
           "scene=%04x finale=%d credits=%d results=%d\n",
           test_no, music, effects, o->hd_font, frame, audio_frames, peak, magnitude, ending, story, finale,
           credits, frame);
    return 0;
}
