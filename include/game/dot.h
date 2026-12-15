#ifndef GAME_DOT_H
#define GAME_DOT_H

#include "types.h"

// Dot product in the evaluation order used by MultiplyMat3.
inline f32 Dot(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f) { return e * f + (a * b + c * d); }

#endif
