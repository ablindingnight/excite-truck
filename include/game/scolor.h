#ifndef GAME_SCOLOR_H
#define GAME_SCOLOR_H
// Floating-point RGB colour triple for particle systems.
#include "game/common.h"

// Floating-point RGB triple. The default constructor leaves the components untouched.
struct SColor {
    // Unused default color constructor. Neither smoke nor stunt particles construct an SColor.
    SColor(void) {}
    // Stores the RGB floats without clamping. No construction site found in this build.
    SColor(f32 a, f32 b, f32 c) {
        r = a;
        g = b;
        b_ = c;
    }
    f32 r;
    f32 g;
    f32 b_;
};

#endif
