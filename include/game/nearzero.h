#ifndef GAME_NEARZERO_H
#define GAME_NEARZERO_H
// Returns non-zero when |x| <= __float_epsilon[0] (used by carbody, cardmg, betarace, crashmode).
#include "game/common.h"
#include "game/floatops.h"

/* Helper name unproven */
inline int NearZero(f32 x) { return FAbs(x) <= __float_epsilon[0]; }

#endif
