#ifndef GAME_DOT3_H
#define GAME_DOT3_H

#include "types.h"

// a 2D dot product: a.x*b.x + a.y*b.y (six units carried their own copy)
inline f32 Dot2D(f32 ax, f32 ay, f32 bx, f32 by) { return ax * bx + ay * by; }

// three products summed (arguments in pairs: a*b + c*d + e*f)
inline f32 Dot3(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f) { return a * b + c * d + e * f; }

#endif
