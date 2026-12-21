#ifndef GAME_SCOLOR_H
#define GAME_SCOLOR_H
// Floating-point RGB colour triple for particle systems. Names unproven.
#include "game/common.h"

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
