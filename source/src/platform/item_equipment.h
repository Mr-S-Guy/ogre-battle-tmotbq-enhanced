// Item reference. Read the installed tables with field_manual.h's checked accessors.
#pragma once
#include <stddef.h>

// 03:8B13 and 04:DB32. Only player weapon attacks (codes 00..1F)
// take this element. Accessories through item 70 can change it too.
static int item_attack_element(int id) {
    if (id < 1 || id > 70 || !g_rom || g_rom_size <= 0x5ae3bu + id) return -1;
    unsigned type = book_byte(0x5ae3bu + id);
    return type <= 5 ? (int)type : -1;
}

static const char *item_equipment_text(int id) {
    // 03:EC69 marks undead. 03:B883 checks for White before the hit roll.
    switch (item_attack_element(id)) {
        case 0: return "Sets weapon element to Fire.";
        case 1: return "Sets weapon element to Cold.";
        case 2: return "Sets weapon element to Lightning.";
        case 3: return "Sets weapon element to Black.";
        case 4: return "Sets weapon element to Physical.";
        case 5: return "White weapon element. Can hit undead.";
        default: return NULL;
    }
}

// Shop slots at 07:CACA. 05:9D87 charges ten times the unsigned item value.
// Rows 0..28 are normal shop stock. MERCHANT (06:9EE9) opens row 29,
// the five bytes immediately after the shop rows exported to shops.tsv.
static int item_buy_price(int id) {
    if (id < 1 || id > 200) return -1;
    for (unsigned i = 0; i < 30 * 5; ++i)
        if (book_byte(0x3caca + i) == (unsigned)id)
            return 10 * book_word(0x3c610 + 2 * id);
    return -1;
}

// 06:8FA7..9043 sells inventory items for five times their value.
static int item_sell_price(int id) {
    if (id < 1 || id > 200 || !g_rom || g_rom_size < 0x3c612u + 2 * id) return -1;
    return 5 * book_word(0x3c610 + 2 * id);
}
