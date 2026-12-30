#ifndef GAME_FLOOR_H
#define GAME_FLOOR_H

// Single-precision floor helper (used by betarace, xlobj and zone).
#include <math.h>
#include "types.h"

// Rounds down with floor and returns the integral result as a float, including for negative inputs.
inline f32 Floor(f32 x) { return floor(x); }

#endif
