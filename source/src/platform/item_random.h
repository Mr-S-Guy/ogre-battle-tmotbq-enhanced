// US game. Every buried treasure and eligible Roshian Temple rolls
// from 05:C059. The separate victory drop uses 05:C0A2.
#pragma once
#include <stddef.h>

static const char *item_random_note(int id) {
    if(id>=8 && id<=99)
        return "Each find gives one of 92 items. Send a unit or use a Dowsing Rod for buried treasure. On your first temple visit before victory, higher leader LUK helps you find an item.";
    if(id>=151 && id<=181)
        return "Win a battle and wipe out the entire enemy unit for about a 10% chance of a drop. This is one of 31 possible items.";
    return NULL;
}

// Each position is the center of a temple on a 3 by 3 grid over the
// full stage. Includes hidden temples. Only list2 routes reaching event
// opcode 24 are counted. Two mutually exclusive branches share one site.
static const struct {int stage;const char *place;} item_visits[]={
    {0,"Center"},
    {1,"Center"},
    {2,"N, NE"},
    {3,"NE, Center, E"},
    {4,"NW"},
    {5,"NW"},
    {6,"SW"},
    {7,"E, SW"},
    {8,"Center, SW"},
    {9,"NW, Center, SE"},
    {10,"N"},
    {11,"NW, E, SW, S"},
    {12,"N, Center, SW, SE"},
    {13,"N, NE, Center, E, S"},
    {14,"W, S, SE"},
    {15,"E"},
    {17,"NW, NE, SW, S"},
    {19,"NW, N, E, SW, S"},
    {20,"NE"},
    {21,"NW, NE, SW"},
    {22,"Center, SW, S"},
    {23,"N, NE, Center"},
    {24,"NW, N, W, SE"},
    {25,"NE, S"},
    {26,"E, SW"},
    {28,"N, W x2, E"},
    {29,"Center"},
};
