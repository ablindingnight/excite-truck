#ifndef GAME_SPOT_H
#define GAME_SPOT_H

#include "types.h"

struct V2C;

// A ground position set from an x/z point (y = 0), for aiobst, ball and boostman. It is never inlined: all three
// units call the one copy in aiobst. Plain x/y/z, not derived from ValVec3.
struct Spot {
    void From(const V2C& v);
    // Unused: only never-built boost areas read it (aiobst drops its From result; no ball is made). World x, from 2D x.
    f32 x;
    // Unused for the same reason. Height: From sets 0; the boost areas would set ground height over it.
    f32 y;
    // Unused for the same reason. World z, the 2D point's second coordinate (From).
    f32 z;
};

#endif
