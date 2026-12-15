#ifndef GAME_FLOATOPS_H
#define GAME_FLOATOPS_H

#include "types.h"

// Existing scalar float primitives shared without unrelated integer helpers.
// modeinl.cpp holds the copy of Lerp the linker kept.
inline f32 Lerp(f32 a, f32 b, f32 t) { return a + t * (b - a); }
inline f32 MinF(f32 a, f32 b) { return a < b ? a : b; }
inline f32 FAbs(f32 x) { return (f32)__fabs(x); }

#endif
