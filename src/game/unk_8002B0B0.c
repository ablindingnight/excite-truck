// Single-precision sqrt wrapper imported from github.com/orangedude27/excite-truck (CC0).
// File name unproven.
#include "types.h"
#include <math.h>
// Computes single-precision square root via double-precision sqrt.

f32 sqrt_float_value(f64 x) {
    return (f32) sqrt((f32) x);
}

