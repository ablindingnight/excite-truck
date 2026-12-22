#ifndef GAME_EASE_H
#define GAME_EASE_H
// Odd smoothstep: -2|x|^3 + 3x^2 with the sign of x, clamped to -1..1 (used by cammgr, camfov, namedcam,
// caruimod, loading, mroll, betarace, chalpath, ringchal and zone). Twelve more files call it.
#include "types.h"

// modeinl.cpp holds the copy the linker kept. Helper name unproven
inline f32 Ease(f32 x) {
    if (x < -1.0f) {
        return -1.0f;
    }
    if (x > 1.0f) {
        return 1.0f;
    }
    if (x > 0.0f) {
        return -2.0f * x * x * x + 3.0f * x * x;
    }
    return -2.0f * x * x * x - 3.0f * x * x;
}

#endif
