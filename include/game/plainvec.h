#ifndef GAME_PLAINVEC_H
#define GAME_PLAINVEC_H
// ValV3 derives from RVec3 and takes x, y and z as three floats.
// Ground drawing stores corners in ValV3 arrays and particle setup builds spread vectors.

#include "game/common.h"

// A ValVec3 built from three floats.
struct ValV3 : RVec3 {
    // Leaves coordinates unset for terrain corners and effect data. No shipped obstacle action builds a launch vector.
    ValV3(void) {}
    // Builds a ValV3 from the three supplied coordinates in x, y, z order.
    ValV3(f32 x_, f32 y_, f32 z_) {
        x = x_;
        y = y_;
        z = z_;
    }
};

#endif
