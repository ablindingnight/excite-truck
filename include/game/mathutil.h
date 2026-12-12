#ifndef GAME_MATHUTIL_H
#define GAME_MATHUTIL_H

// Small scalar helpers the game expands inline in many units. Each unit used to carry its own copies under invented
// names (Lerp, LerpF, FrameLerp, MaxF, FMax, Max, AbsF, ...); identical bodies are now defined once here
// (aids audit 2, 2026-11-16: each unit converted only where it is code-identical on every function).
// Helper names unproven.
#include "types.h"
#include "game/argb.h"

// a + t * (b - a)
inline f32 Lerp(f32 a, f32 b, f32 t) { return a + t * (b - a); }
// a + t * d (a step along d)
inline f32 AddScaledF(f32 a, f32 d, f32 t) { return a + t * d; }
// v mapped from lo..hi to 0..1 (no clamp)
inline f32 InvLerp(f32 lo, f32 hi, f32 v) { return (v - lo) / (hi - lo); }
// three products summed (arguments in pairs: a*b + c*d + e*f)
inline f32 Dot3(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f) { return a * b + c * d + e * f; }
// x*x + y*y
inline f32 Len2(f32 x, f32 y) { return x * x + y * y; }
// a 2D dot product: a.x*b.x + a.y*b.y (six units carried their own copy)
inline f32 Dot2D(f32 ax, f32 ay, f32 bx, f32 by) { return ax * bx + ay * by; }
inline f32 Sq(f32 x) { return x * x; }
// out = v * k for three floats (aicar and carbody carried identical copies)
inline void ScaleTo(f32* o, const f32* v, f32 k) { o[0] = v[0] * k; o[1] = v[1] * k; o[2] = v[2] * k; }
// a 0..1 alpha over a 24-bit colour: alpha << 24 | rgb
inline u32 AlphaRGB(f32 a, u32 rgb) { return ((int)(255.0f * a) << 24) | rgb; }
// a product whose second factor arrives as an inline parameter (keeps the variable first)
inline f32 Mul(f32 a, f32 b) { return a * b; }
inline f32 DegToRad(f32 d) { return 0.017453292f * d; }

inline f32 MaxF(f32 a, f32 b) { return a > b ? a : b; }
inline f32 MinF(f32 a, f32 b) { return a < b ? a : b; }
inline int MaxI(int a, int b) { return a > b ? a : b; }
inline int MinI(int a, int b) { return a < b ? a : b; }
// an int limited to 0..255 (a colour channel)
inline int ClampByte(int v) { return MinI(MaxI(v, 0), 0xFF); }

// the blend with t clamped to 0..1, and with t worked out from x in lo..hi (names unproven)
inline f32 LerpClamped(f32 a, f32 b, f32 t) { return Lerp(a, b, MaxF(MinF(1.0f, t), 0.0f)); }
inline f32 LerpRange(f32 lo, f32 hi, f32 a, f32 b, f32 x) { return Lerp(a, b, MaxF(MinF(1.0f, (x - lo) / (hi - lo)), 0.0f)); }

// |x| through the double fabs, narrowed to float
inline f32 FAbs(f32 x) { return (f32)__fabs(x); }
inline double AbsD(double x) { return __fabs(x); }
// |x| of a float through AbsD. Retail has this body as a separate function (0x8017F70C, physdriver).
inline f32 AbsFloat(f32 x) { return AbsD(x); }

// Existing value-returning generic maximum, shared with the UI style evaluators.
template<class T> static inline T StyleMaximum(const T& a,const T& b) {return a>b?a:b;}

#endif
