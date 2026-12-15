#ifndef GAME_VALVEC4_H
#define GAME_VALVEC4_H

#include "game/common.h"
#include "game/floatval.h"

// A plain four-component value (render culling, animation scales and whole solver records). Name unproven.
struct ValVec4 {
    void Set(f32 nx, f32 ny, f32 nz, f32 nw) {
        x = nx;
        y = ny;
        z = nz;
        w = nw;
    }
    FloatVal W(void) const { return FloatVal(w); }
    f32 x, y, z, w;
};

#endif
