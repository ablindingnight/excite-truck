#ifndef GAME_FLOATVAL_H
#define GAME_FLOATVAL_H

#include "game/common.h"

// One float as a class of its own: what a 4-vector's W() returns. The game copies it as a word when it converts a
// solver record into a game-side vector, which a plain f32 never is. Name unproven.
struct FloatVal {
    FloatVal(f32 a) { v = a; }
    operator f32(void) const { return v; }
    f32 v;
};

#endif
