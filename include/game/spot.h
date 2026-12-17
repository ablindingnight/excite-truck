#ifndef GAME_SPOT_H
#define GAME_SPOT_H

#include "types.h"

struct V2C;

// A ground position set from an x/z point (y = 0), for aiobst, ball and boostman. It is never inlined: all three
// units call the one copy in aiobst. Plain x/y/z, not derived from ValVec3. Name unproven.
struct Spot {
    void From(const V2C& v);
    f32 x;
    f32 y;
    f32 z;
};

#endif
