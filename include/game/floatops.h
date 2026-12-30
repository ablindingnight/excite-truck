#ifndef GAME_FLOATOPS_H
#define GAME_FLOATOPS_H
// Camera code uses Lerp for positions and field of view. Lerp uses t as given.
// LerpClamped limits t to [0, 1]. LerpRange normalizes and clamps the input
// before interpolating between the output values.

#include "types.h"
#include "game/maxf.h"

// Existing scalar float primitives shared without unrelated integer helpers.
// modeinl.cpp holds the copy of Lerp the linker kept.
inline f32 Lerp(f32 a, f32 b, f32 t) { return a + t * (b - a); }
// Picks a only for a strict less-than comparison, so ties and unordered comparisons select b.
inline f32 MinF(f32 a, f32 b) { return a < b ? a : b; }
// Takes the absolute value with the compiler intrinsic and casts its result back to f32.
inline f32 FAbs(f32 x) { return (f32)__fabs(x); }
// The blend with t clamped to 0..1, and with t worked out from x in lo..hi.
// betarace.cpp holds the copy of LerpRange the linker kept.
inline f32 LerpClamped(f32 a, f32 b, f32 t) { return Lerp(a, b, MaxF(MinF(1.0f, t), 0.0f)); }
// Clamps the fraction (x - lo) / (hi - lo) to [0, 1] before interpolating from a to b. No zero-span check.
inline f32 LerpRange(f32 lo, f32 hi, f32 a, f32 b, f32 x) {
    return Lerp(a, b, MaxF(MinF(1.0f, (x - lo) / (hi - lo)), 0.0f));
}

#endif
