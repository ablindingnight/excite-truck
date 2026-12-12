#ifndef GAME_UPCROSS_H
#define GAME_UPCROSS_H

#include "game/rvec.h"
#include <revolution/MTX/vec.h>

// World up crossed with a vector, shared by vehicle physics and water rendering.
static inline void UpCross(Vec* out, const Vec* v) {
    RVec3 up(0.0f, 1.0f, 0.0f);
    PSVECCrossProduct(&up, v, out);
}

#endif
