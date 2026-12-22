#ifndef GAME_FLOATVAL_H
#define GAME_FLOATVAL_H

#include "game/common.h"

// One float as a class of its own: what a 4-vector's W() returns, and the type of a few values that are built up in
// steps (a height, the width of a piece of text). The shipped game passes these values as this small class, not as
// plain floats. Name unproven.
struct FloatVal {
    FloatVal(f32 a) { v = a; }
    FloatVal& operator=(f32 a) {
        v = a;
        return *this;
    }
    FloatVal& operator+=(f32 a) {
        v += a;
        return *this;
    }
    operator f32&(void) { return v; }
    operator f32(void) const { return v; }
    f32 v;
};

#endif
