// Source-level check against the installed SNES routines. No external assets
// are included. Uses synthetic formation records in private WRAM only.
// Exhaustively exercise the 101 effective class IDs, including boss classes
// and deliberately illegal leadership combinations. This is not a playthrough.
#include "core/snes.h"
#include "platform/platform.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define R g_wram
static unsigned cases, checks;
// RTS goes to a sentinel address. A hit instead stops at the call to
// apply HP damage, after both combat formulas have run.
static void execute(int pc, int stop) {
    cpu = (Cpu){.pb = 3, .pc = pc, .db = 3, .d = 0, .s = 0x1dfa, .fm = 1, .fx = 0, .fi = 1};
    R[0x1dfb] = 0x10;
    R[0x1dfc] = 0x46;
    for (int i = 0; i < 18000; i++) {
        interp_one();
        if (cpu.pb == 3 && cpu.pc == stop)
            return;
        if (cpu.pc == 0x4611 && cpu.s == 0x1dfc) {
            if (stop < 0)
                return;
            break;
        }
    }
    fprintf(stderr, "Unexpected stop or timeout at %02x:%04x %04x for call %04x\n", cpu.pb, cpu.pc, cpu.s,
            pc);
    exit(2);
}
static void run(int pc) { execute(pc, -1); }
// Signed difference after the absolute compatibility gap. The original
// code adds 30 before looking up thresholds in 03:84CC and steps in 03:84DC.
static int adjustment(int diff) {
    return diff < -30   ? -3
           : diff < -20 ? -2
           : diff < -10 ? -1
           : diff < 0   ? 0
           : diff < 10  ? 1
           : diff < 20  ? 2
           : diff < 30  ? 3
                        : 4;
}
static void ck(int a, int e, int leader, int member, int condition, int line) {
    checks++;
    if (a != e) {
        fprintf(stderr, "line %d: lead %d mem %d special %d got %d expected %d\n", line, leader, member,
                condition, a, e);
        exit(1);
    }
}
#define CHECK(a, e) ck((a), (e), leader, member, condition, __LINE__)
static int value(int ptr) { return R[ptr] | R[ptr + 1] << 8; }
static void wr(int ptr, int x) {
    R[ptr] = x;
    R[ptr + 1] = x >> 8;
}
static int compatibility(int id) { return g_rom[0x1f63b + id]; }
static void experiment(int leader, int member, int condition, int d0, int d1, int d2) {
    // Two player slots, one enemy slot, then sentinel. Mark knockout
    // cases in both the roster and the synthetic combat slot so that
    // each of the two checks can be exercised independently of 03:819F.
    memset(R + 0xe81, 255, 225);
    R[0xe81] = 1;
    R[0xe82] = 2;
    R[0xe81 + 125] = 101;
    R[0x07ba + 1] = R[0x085a + 1] = leader;
    R[0x07ba + 2] = R[0x085a + 2] = member;
    R[0x07ba + 101] = R[0x085a + 101] = 2;
    R[0x08fa + 1] = 0x80 | (condition == 1);
    R[0x08fa + 2] = condition == 2;
    R[0x08fa + 101] = 0x80;
    R[0xf93d] = 0;
    R[0xf93e] = 25;
    R[0xf94b] = 1;
    R[0xf94c] = 101;
    for (int k = 0; k <= 3; k++) {
        R[0xf977 + k] = k == 3 ? 255 : k;
        R[0xf98c + k] = k == 2 ? 125 : k;
        R[0xf982 + k] = k == 2 ? 1 : k == 0 && condition == 1 ? 128 : k == 1 && condition == 2 ? 128 : 0;
        R[0xf996 + k] = 2;
    }
    R[0xf941] = 6;
    int gap = abs(compatibility(leader) - compatibility(member));
    int stat[] = {0xf879, 0xf88d, 0xf8a1}, diff[] = {d0, d1, d2};
    for (int k = 0; k < 3; k++) {
        wr(stat[k], 99 + diff[k]);
        wr(stat[k] + 2, 99);
        wr(stat[k] + 4, 67);
    }
    wr(0xf8c9, 99 + d1);
    wr(0xf8cb, 99);
    wr(0xf8cd, 67);
    int counts[] = {2, 2, 2};
    if (condition == 0) {
        // Verify the battle setup helper too, with no equipment. The high
        // nibble of each formation byte is the row's attack count.
        int roster[] = {1, 2, 101}, unit[] = {0, 1, 125}, classes[] = {leader, member, 2};
        int pos[] = {0, 6, 2};
        for (int i = 0; i < 3; i++) {
            int id = roster[i];
            if (id < 100)
                R[0xf5bc + id] = 0;
            R[0xf24c + id] = value(0xf879 + 2 * i);
            R[0xf2ec + id] = value(0xf88d + 2 * i);
            R[0xf38c + id] = value(0xf8a1 + 2 * i);
            int rows = g_rom[0x1f50c + classes[i]];
            counts[i] = pos[i] < 5 ? rows >> 4 : rows & 15;
            R[0x0dcd + unit[i]] = (counts[i] << 4) | pos[i];
        }
        run(0x819f);
        for (int k = 0; k < 3; k++) {
            CHECK(value(stat[k]), 99 + diff[k]);
            CHECK(value(stat[k] + 2), 99);
            CHECK(value(stat[k] + 4), 67);
        }
    }
    // Princess is a separate action-count effect on the player's side.
    run(0x83ad);
    CHECK(R[0xf996], counts[0] + (leader == 34 && condition != 1));
    CHECK(R[0xf997], counts[1] + (leader == 34 && condition != 2));
    CHECK(R[0xf998], counts[2]);
    CHECK(R[0xf941], counts[0] + counts[1] + counts[2] + (leader == 34) * (condition ? 1 : 2));
    // The three battle stats each use their own comparison.
    run(0x83db);
    for (int k = 0; k < 3; k++) {
        CHECK(value(stat[k]), 99 + diff[k]);
        CHECK(value(stat[k] + 2), 99 + (condition ? 0 : adjustment(diff[k] - gap)));
        CHECK(value(stat[k] + 4), 67);
    }
    CHECK(value(0xf8cb), value(0xf88f));
    cases++;
}
// Extra copies of a class should not stack leadership or actions.
// Insert another copy of the leader plus a Princess and vary who leads.
// The original target is always slot 1, the enemy slot 2.
static void duplicates(int leader, int member) {
    const int condition = 0;
    experiment(leader, member, 0, 0, 0, 0);
    // Restore the original action counts before testing the larger formation.
    R[0xf996] -= leader == 34;
    R[0xf997] -= leader == 34;
    int actions = R[0xf997];
    R[0xf941] = R[0xf996] + R[0xf997] + R[0xf998] + 4;
    R[0xf977 + 3] = 3;
    R[0xf977 + 4] = 4;
    R[0xf977 + 5] = 255;
    R[0xf98c + 3] = 2;
    R[0xf98c + 4] = 3;
    R[0xe81 + 2] = 3;
    R[0xe81 + 3] = 4;
    R[0x085a + 3] = R[0x07ba + 3] = leader;
    R[0x085a + 4] = R[0x07ba + 4] = 34;
    R[0x08fa + 3] = R[0x08fa + 4] = 0;
    R[0xf982 + 3] = R[0xf982 + 4] = 0;
    R[0xf996 + 3] = R[0xf996 + 4] = 2;
    int stat[] = {0xf879, 0xf88d, 0xf8a1};
    for (int k = 0; k < 3; k++) {
        wr(stat[k] + 2, 99);
        wr(stat[k] + 6, 180);
        wr(stat[k] + 8, 230);
    }
    run(0x83ad);
    CHECK(R[0xf997], actions + (leader == 34));
    CHECK(R[0xf996 + 3], 2 + (leader == 34));
    CHECK(R[0xf996 + 4], 2 + (leader == 34));
    run(0x83db);
    for (int k = 0; k < 3; k++)
        CHECK(value(stat[k] + 2), 99 + adjustment(-abs(compatibility(leader) - compatibility(member))));
}
extern void run_frame(void);
static int terrain(int cls, int kind) {
    int type = g_rom[0xe194u + cls];
    return (g_rom[0x1f8ff + type * 10 + kind / 2] >> (4 * (kind % 2))) & 15;
}
static int word(int addr) { return g_rom[0x10000 + addr] + 256 * g_rom[0x10000 + addr + 1]; }
static int damage;
// Physical and fire magic with the follower both attacking and defending.
// Inputs include actual terrain and resistance tables. The fixture sets the
// KISS flag directly to isolate the effect on combat math.
static void hit(int leader, int member, int condition, int magic, int incoming) {
    int from = incoming ? 2 : 1, to = incoming ? 1 : 2;
    int kind = (leader + member) % 14;
    R[0xf925] = kind;
    R[0xf926] = 60;
    R[0xf92e] = 0;
    R[0xf931] = 0;
    R[0xf934] = incoming ? 0 : 255;
    R[0xf938] = incoming ? 2 : member;
    R[0xf939] = from;
    R[0xf93a] = magic ? 0x20 : 0x10;
    R[0xf93b] = magic ? 0 : 4;
    R[0xf9c8] = to;
    R[0xf9c9] = 255;
    R[0xf901] = R[0xf901 + 25] = 0;
    R[0xf982 + 1] = condition ? 4 : 0;
    // Pin the next two stock RNG draws to 2 and 5 (eight-way rolls).
    wr(0x11c6, 0);
    R[0x11ca] = 75;
    R[0x11cc] = 179;
    R[0xf8b5 + 1] = 40;
    R[0xf8b5 + 2] = 60;
    int resistance = g_rom[(magic ? 0x1f705 : 0x1f6a0) + (incoming ? member : 2)];
    R[(magic ? 0xf685 : 0xf621) + 2] = resistance;
    int slot1 = magic ? value(0xf8a3) : value(0xf87b);
    int slot2 = magic ? value(0xf8a5) : value(0xf87d);
    // Difference between ALI and daylight is 20 for the ally and
    // zero for the enemy. KISS enters before resistance scaling.
    int first = (slot1 / 2) + 2 * terrain(member, kind) - 4 + 8 * condition;
    int second = (slot2 / 2) + 2 * terrain(2, kind);
    int base = word(0xc25d) + (incoming ? second : first) + 2 + 1;
    int def = ((incoming ? first : second) + 5 + 3) * resistance / 100 + word(0xc1a2);
    execute(0xbd19, 0xc189);
    CHECK(value(0xf949), base);
    CHECK(value(0x04), base > def ? base - def : 1);
    damage++;
}
int __wrap_headless_run(const Options *o) {
    (void)o;
    // Let the game install its RAM call trampoline (for the normal RNG).
    for (int i = 0; i < 40; i++)
        run_frame();

    for (int leader = 1; leader <= 101; leader++)
        for (int member = 1; member <= 101; member++) {
            int gap = abs(compatibility(leader) - compatibility(member));
            experiment(leader, member, 0, 0, 0, 0);
            experiment(leader, member, 0, 25, -17, 13);
            for (int condition = 0; condition <= 1; condition++)
                for (int magic = 0; magic <= 1; magic++)
                    for (int inc = 0; inc <= 1; inc++)
                        hit(leader, member, condition, magic, inc);
            experiment(leader, member, 1, 25, -17, 13);
            experiment(leader, member, 2, 25, -17, 13);
            for (int threshold = -30; threshold <= 30; threshold += 10)
                experiment(leader, member, 0, gap + threshold - 1, gap + threshold, gap + threshold + 1);
        }
    printf("PASS %u leader cases across 101 x 101 synthetic class pairs. "
           "Includes 03:819F setup, 03:83AD actions and 03:83DB stats.\n",
           cases);
    printf("PASS %d ordinary hit calculations, physical and magical, both directions, KISS on/off.\n",
           damage);
    const int leads[] = {2, 13, 14, 15, 16, 17, 18, 22, 34};
    unsigned multi = 0;
    for (unsigned i = 0; i < sizeof leads / sizeof *leads; i++)
        for (int target = 1; target <= 101; target++) {
            duplicates(leads[i], target);
            multi++;
        }
    printf("PASS %u additional synthetic duplicate support formations. %u total assertions.\n", multi,
           checks);
    return 0;
}
