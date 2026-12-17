#ifndef GAME_CATCHUP_H
#define GAME_CATCHUP_H
// Catch-up control of two bodies moving along a line (catchup.cpp). Names are guesses.
#include "game/common.h"

// Position, speed and acceleration of the follower (1) and of the body it follows (2).
struct Motion {
    f32 p1;  // offset 0x0
    f32 v1;  // offset 0x4
    f32 a1;  // offset 0x8
    f32 p2;  // offset 0xC
    f32 v2;  // offset 0x10
    f32 a2;  // offset 0x14

    f32 Dp(void) const { return p2 - p1; }
    f32 Dv(void) const { return v2 - v1; }
};

extern "C" {
f32 CalculateCatchupAcceleration(Motion* m);
}

#endif
