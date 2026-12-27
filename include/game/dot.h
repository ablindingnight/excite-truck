#ifndef GAME_DOT_H
#define GAME_DOT_H
// Dot sums the products of three adjacent pairs of floats.
// Mat3Mul uses it for matrix entries even when the output replaces an input.

#include "types.h"

// a * b + c * d + e * f, added as e * f + (a * b + c * d), the order Mat3Mul (mat3_inl.h) uses. modeinl.cpp has its
// own copy for MultiplyMat3.
inline f32 Dot(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f) { return e * f + (a * b + c * d); }

#endif
