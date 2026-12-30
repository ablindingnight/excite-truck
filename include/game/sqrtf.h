#ifndef GAME_SQRTF_H
#define GAME_SQRTF_H
// Single-precision square root wrapper over double sqrt.
#include "types.h"

extern "C" {
double sqrt(double x);
}

// Converts the float to double for sqrt and narrows the square root back to a float.
static inline f32 SqrtF(f32 v) { return (f32)sqrt(v); }

#endif
