#ifndef GAME_ROUND_H
#define GAME_ROUND_H
// Rounds a float half away from zero to int (used by garage, heightfld, interlude, betarace).
#include "types.h"

// Rounds to the nearest integer with halfway cases away from zero by adding or subtracting half before the cast.
static inline int Round(f32 x) { return (int)(x < 0.0f ? x - 0.5f : 0.5f + x); }

#endif
