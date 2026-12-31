// Original US game. These entries describe the Use Item action, separate
// from equipment bonuses and inventory checks made by story events.
#pragma once
#include <stddef.h>

static int item_usable(int id) {
    // 06:8BED rejects IDs below 0x97 or at least 0xB8.
    return id >= 151 && id <= 183;
}

static const char *item_use_text(int id) {
    // In the same order as the handler table at 06:8D22. Class names
    // follow the Classes guide. Numeric ranges include both endpoints.
    static const char *const effects[] = {
        /* 151 */ "Turns a Beast Master into a Dragoner.",
        /* 152 */ "Turns a Mage into a Sorcerer.",
        /* 153 */ "Turns a Sorcerer into a Lich or a Tiamat into a Zombie Dragon.",
        /* 154 */ "Turns a Knight or an Evil One into a Vampyre.",
        /* 155 */ "Turns an Amazon into a Princess.",
        /* 156 */ "Turns a Pumpkin Head into a Halloween.",
        /* 157 */ "Raises one character by 1 level and resets EXP to 0. The item is spent even at level 99.",
        /* 158 */ "Raises max HP by 1-20, up to 999. Current HP stays the same. Skeletons, Wraiths, Ghosts and Phantoms gain no HP.",
        /* 159 */ "Raises one character's strength (STR) by 5-10, up to 255.",
        /* 160 */ "Raises one character's agility (AGI) by 5-10, up to 255.",
        /* 161 */ "Raises one character's intelligence (INT) by 5-10, up to 255.",
        /* 162 */ "Raises one character's charisma (CHA) by 5-10, up to 100.",
        /* 163 */ "Raises one character's alignment (ALI) by 5-10, up to 100.",
        /* 164 */ "Raises one character's luck (LUK) by 5-10, up to 100.",
        /* 165 */ "Restores up to 50 HP to one living character.",
        /* 166 */ "Restores up to 100 HP to one living character.",
        /* 167 */ "Revives one fallen character at full HP.",
        /* 168 */ "Starts a neutral encounter for the selected unit. The game picks one of this map's three encounters.",
        /* 169 */ "Restores up to 100 HP to each living member of one unit.",
        /* 170 */ "Adds a Dragon, Golem, Imp or Faerie 2 levels below your Lord (min 1). Large allies need two spaces. Wasted if full.",
        /* 171 */ "Adds a Tigerman 2 levels below your Lord (min 1). Spent even if the unit or army is full.",
        /* 172 */ "Draws one Tarot card. You can replace a card if all 14 slots are full. The item is spent even if you decline.",
        /* 173 */ "Returns one deployed unit to reserve. You cannot recall your Lord's unit.",
        /* 174 */ "Collects one random buried treasure on this map. Spent even if no treasure remains.",
        /* 175 */ "Opens a special shop for stat-raising items. Leave an inventory slot open to make a purchase.",
        /* 176 */ "Brings all other deployed allies to your Lord's position and clears their movement orders.",
        /* 177 */ "Tries to recruit enemies in slots 2-5. Your Lord's CHA, LUK and class compatibility affect the odds.",
        /* 178 */ "Teleports one friendly unit to a town or headquarters you control. Temples are not valid destinations.",
        /* 179 */ "Breaks walls on four maps. Using it elsewhere wastes the item. See Locations for the map names.",
        /* 180 */ "Before noon, resets the clock to midnight. From noon on, sets it to one minute before midnight.",
        /* 181 */ "Before noon, sets the clock to one minute before noon. From noon on, resets it to noon.",
        /* 182 */ "Reveals a random hidden town or temple. Cannot find Chaos Gates. Spent even if no hidden sites remain.",
        /* 183 */ "Lets the selected Witch recruit Pumpkin Heads as well as Hellhounds."
    };
    return item_usable(id) ? effects[id - 151] : NULL;
}
