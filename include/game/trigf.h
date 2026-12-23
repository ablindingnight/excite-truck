#ifndef GAME_TRIGF_H
#define GAME_TRIGF_H
// Float sine, cosine and arc tangent through the double functions. Apart from rotvec.h so that units which
// cannot take the SDK vector types (xlobj, carmodel) share them too. Names unproven.
#include <math.h>
#include "types.h"

extern "C" {
double cos(double x);
double sin(double x);
double atan2(double y, double x);
double fmod(double x, double y);
}

inline f32 SinF(f32 x) { return (f32)sin(x); }
inline f32 CosF(f32 x) { return (f32)cos(x); }
inline f32 Atan2F(f32 y, f32 x) { return (f32)atan2(y, x); }

// Wrapped rotation from angular speed and elapsed time.
static inline f32 BumpAngle(f32 radiansPerSecond, f32 time) { return fmod(radiansPerSecond * time, 2.0f * M_PI); }

#endif
