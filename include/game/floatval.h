#ifndef GAME_FLOATVAL_H
#define GAME_FLOATVAL_H

#include "game/common.h"

// One float as a class of its own: what a 4-vector's W() returns. Retail moves the w lane this way when it converts a
// solver record into a game-side vector: the float is stored, copied as a word (lwz/stw) and loaded again, which a
// plain f32 never is. Name unproven.
struct FloatVal {
    FloatVal(f32 a) { v = a; }
    operator f32(void) const { return v; }
    f32 v;
};

#endif
