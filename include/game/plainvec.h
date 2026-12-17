#ifndef GAME_PLAINVEC_H
#define GAME_PLAINVEC_H

#include "game/common.h"

// A ValVec3 built from three floats.
struct ValV3 : RVec3 {
    ValV3(void) {}
    ValV3(f32 x_, f32 y_, f32 z_) {
        x = x_;
        y = y_;
        z = z_;
    }
};

#endif
