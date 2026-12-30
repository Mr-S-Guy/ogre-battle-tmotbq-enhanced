// Display-only accounting for points a noon check could not deduct.
#pragma once
#include <stdint.h>
void map_penalty_install(void);
uint16_t map_penalty_skipped(void);
void map_penalty_restore(uint16_t skipped);
