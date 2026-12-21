#ifndef GAME_SQRTF_H
#define GAME_SQRTF_H
// Single-precision square root wrapper over double sqrt (used by minworld, pickup, and ball).
#include "types.h"

extern "C" {
double sqrt(double x);
}

/* Helper name unproven */
static inline f32 SqrtF(f32 v) { return (f32)sqrt(v); }

#endif
