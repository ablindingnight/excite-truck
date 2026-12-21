#ifndef GAME_FLOOR_H
#define GAME_FLOOR_H

// Single-precision floor helper (used by heightfld, blimpcam, carbody, betarace, xlobj, zone).
#include <math.h>
#include "types.h"

inline f32 Floor(f32 x) { return floor(x); }

#endif
