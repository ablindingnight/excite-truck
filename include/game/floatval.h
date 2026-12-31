#ifndef GAME_FLOATVAL_H
#define GAME_FLOATVAL_H

#include "game/common.h"

// One float as a class of its own: what a 4-vector's W() returns, and the type of a few values that are built up in
// steps (a height, the width of a piece of text).
struct FloatVal {
    // Initializes the wrapper's single float from the supplied scalar.
    FloatVal(f32 a) { v = a; }
    // Replaces the stored float and returns this FloatVal by reference.
    FloatVal& operator=(f32 a) {
        v = a;
        return *this;
    }
    // Adds a to v and returns *this. Both uses are in the fake heightfield generator, which the world skips.
    FloatVal& operator+=(f32 a) {
        v += a;
        return *this;
    }
    // Lets a non-const FloatVal stand in for its stored float by writable reference.
    operator f32&(void) { return v; }
    // Copies the scalar out of a const FloatVal, including the value returned by a vector's W accessor.
    operator f32(void) const { return v; }
    // The float itself: the constructor, = and += set it; the two conversions hand it out.
    f32 v;
};

#endif
