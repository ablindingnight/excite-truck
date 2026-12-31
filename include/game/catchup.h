#ifndef GAME_CATCHUP_H
#define GAME_CATCHUP_H
// Catch-up control of two bodies moving along a line (catchup.cpp).
#include "game/common.h"

// Position, speed and acceleration of the follower (1) and of the body it follows (2).
struct Motion {
    // An AI follow order would start the follower at minus the gap. No US interlude issues that order.
    f32 p1;  // offset 0x0
    // Unused following speed. Interlude orders would subtract it from the lead car's predicted speed at intercept.
    f32 v1;  // offset 0x4
    // Follower acceleration in the catch-up equation. Follow orders use 0.5 plus the requested speed minus car speed.
    f32 a1;  // offset 0x8
    // Target position. Follow orders put the lead car at zero and the follower at minus the gap.
    f32 p2;  // offset 0xC
    // Unused: no shipped interlude orders a car to follow. Lead car speed; a2 is zero, so the stop case never runs.
    f32 v2;  // offset 0x10
    // Unused: no shipped interlude orders a car to follow. Lead car acceleration; the only order sets 0.
    f32 a2;  // offset 0x14

    // Forward separation minus the requested spacing. No shipped interlude gives the AI a follow order.
    f32 Dp(void) const { return p2 - p1; }
    // Lead speed minus follower speed for the catch-up calculation. No US interlude uses either follow order.
    f32 Dv(void) const { return v2 - v1; }
};

f32 CalculateCatchupAcceleration(Motion* m);

#endif
