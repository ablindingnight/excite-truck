#ifndef GAME_NEARZERO_H
#define GAME_NEARZERO_H
// Returns non-zero when |x| <= FLT_EPSILON (used by carbody, cardmg, betarace, crashmode).
#include "game/common.h"
#include "game/floatops.h"

// Accepts values within one FLT_EPSILON of zero, including both endpoints.
inline int NearZero(f32 x) { return FAbs(x) <= FLT_EPSILON; }

#endif
