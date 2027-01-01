#ifndef GAME_CATCHUP_H
#define GAME_CATCHUP_H
// Catch-up control of two bodies moving along a line (catchup.cpp).
#include "game/common.h"

// Position, speed and acceleration of the follower (1) and of the body it follows (2).
struct Motion {
    // Unused: the follower would start at the requested spacing minus the actual forward separation.
    f32 p1;  // offset 0x0
    // Unused: to match speeds at the requested spacing, the game would subtract the follower's
    // current speed from the leader's predicted speed there.
    f32 v1;  // offset 0x4
    // Unused: the game would estimate the follower's acceleration by subtracting the follower's
    // speed from the speed requested by the order, then adding 0.5 to the difference.
    f32 a1;  // offset 0x8
    // Unused: both orders would use zero for the leader's starting position.
    f32 p2;  // offset 0xC
    // Unused: the leader's current speed would stay constant, ruling out the stop calculation.
    f32 v2;  // offset 0x10
    // Unused: both follow orders would set the leader's acceleration to zero.
    f32 a2;  // offset 0x14

    // Forward separation minus the requested spacing. No shipped interlude gives the AI a follow order.
    f32 Dp(void) const { return p2 - p1; }
    // Lead speed minus follower speed for the catch-up calculation. No US interlude uses either follow order.
    f32 Dv(void) const { return v2 - v1; }
};

f32 CalculateCatchupAcceleration(Motion* m);

#endif
