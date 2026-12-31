#ifndef GAME_MATHUTIL_H
#define GAME_MATHUTIL_H

// Small scalar helpers the game expands inline in many units, each defined once here.
#include <math.h>
#include "types.h"
#include "game/argb.h"

// a + t * (b - a)
#include "game/floatops.h"
// a + t * d (a step along d)
inline f32 AddScaledF(f32 a, f32 d, f32 t) { return a + t * d; }
// v mapped from lo..hi to 0..1 (no clamp)
inline f32 InvLerp(f32 lo, f32 hi, f32 v) { return (v - lo) / (hi - lo); }
#include "game/dot3.h"
// Two products summed, shared by AI lateral projection and gate geometry.
static inline f32 SumProd(f32 a, f32 b, f32 c, f32 d) { return a * b + c * d; }

// x*x + y*y
inline f32 Len2(f32 x, f32 y) { return x * x + y * y; }
// Squares a single float by multiplying it by itself.
inline f32 Sq(f32 x) { return x * x; }
// a 0..1 alpha over a 24-bit colour: alpha << 24 | rgb
inline u32 AlphaRGB(f32 a, u32 rgb) { return ((int)(255.0f * a) << 24) | rgb; }
// a product whose second factor arrives as an inline parameter (keeps the variable first)
inline f32 Mul(f32 a, f32 b) { return a * b; }
// Scales degrees by pi divided by 180 without wrapping the angle.
inline f32 DegToRad(f32 d) { return (M_PI / 180.0f) * d; }

#include "game/maxf.h"
// Chooses the greater signed integer, using the second argument on equality.
inline int MaxI(int a, int b) { return a > b ? a : b; }
// Chooses the smaller signed integer, taking b whenever a is at least b.
inline int MinI(int a, int b) { return a < b ? a : b; }
// an int limited to 0..255 (a colour channel)
inline int ClampByte(int v) { return MinI(MaxI(v, 0), 0xFF); }

// x limited to lo..hi. betarace.cpp holds the copy the linker kept. LerpClamped and LerpRange: game/floatops.h.
inline f32 Clamp(f32 x, f32 lo, f32 hi) { return MaxF(MinF(hi, x), lo); }

// Takes a double's absolute value with the compiler intrinsic and returns it at double precision.
inline double AbsD(double x) { return __fabs(x); }
// |x| of a float through AbsD. physdriver.cpp holds the copy the linker kept.
inline f32 AbsFloat(f32 x) { return AbsD(x); }

// Existing value-returning generic maximum, shared with the UI style evaluators.
template <class T> static inline T StyleMaximum(const T& a, const T& b) {
    return a > b ? a : b;
}

#endif
