#ifndef GAME_VALVEC4_H
#define GAME_VALVEC4_H

#include "game/common.h"

// A plain four-component value (render culling, animation scales and whole solver records).
struct ValVec4 {
    // Sets all four components in x, y, z, w order.
    void Set(f32 nx, f32 ny, f32 nz, f32 nw) {
        x = nx;
        y = ny;
        z = nz;
        w = nw;
    }
    f32 x, y, z, w;
};

#endif
