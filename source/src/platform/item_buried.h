// US map-object codes C0 and E0. Each bearing is a third of the
// full stage in both axes, based on the center of the hidden object.
// Multiple spots in the same region are counted together.
#pragma once
#include <stddef.h>
static const char *const item_buried[30]={
    /*  0 */ "W, S",
    /*  1 */ "Center",
    /*  2 */ "NW, W, SE",
    /*  3 */ "Center, E",
    /*  4 */ "NE",
    /*  5 */ "SW, S",
    /*  6 */ "NW, N x3, E, S",
    /*  7 */ "NW, SE x2",
    /*  8 */ NULL,
    /*  9 */ "Center, SW",
    /* 10 */ "W, E, SW, SE",
    /* 11 */ "W, S",
    /* 12 */ "NW, N, Center, S",
    /* 13 */ "N x3, W, SW, S x2, SE x3",
    /* 14 */ "NW, N, NE, W, SW, S x2",
    /* 15 */ "W, S x2, SE",
    /* 16 */ "N, W, Center x3, SW",
    /* 17 */ "NW, N, E, SE x2",
    /* 18 */ "NW, N, NE, S",
    /* 19 */ "N, Center x3, SW x2",
    /* 20 */ "Center, E",
    /* 21 */ "N, NE, SW, SE",
    /* 22 */ "NW, NE x2, Center, E, SE x5",
    /* 23 */ "NE, Center",
    /* 24 */ "N, Center",
    /* 25 */ "NW, NE, W, E",
    /* 26 */ "N, SE x2",
    /* 27 */ "Center x2, E",
    /* 28 */ "SW, SE",
    /* 29 */ "N, Center",
};
