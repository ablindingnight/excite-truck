#ifndef GAME_CLAMP01_H
#define GAME_CLAMP01_H
// Shared 0..1 clamping helpers (upper bound checked first, then lower bound).
#include "types.h"

// Clamps x to 0..1. Anything not above 0, NaN included, gives 0.
static inline f32 Clamp01(f32 x) {
    f32 r = 1.0f < x ? 1.0f : x;
    return r > 0.0f ? r : 0.0f;
}

// How far x is from lo to hi, clamped to 0..1.
static inline f32 Ramp(f32 x, f32 lo, f32 hi) { return Clamp01((x - lo) / (hi - lo)); }

#endif
