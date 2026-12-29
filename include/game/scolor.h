#ifndef GAME_SCOLOR_H
#define GAME_SCOLOR_H
// Floating-point RGB colour triple for particle systems.
#include "game/common.h"

// Floating-point RGB triple. The default constructor leaves the components untouched.
struct SColor {
    SColor(void) {}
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
