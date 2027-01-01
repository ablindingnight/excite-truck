#ifndef GAME_CAMFRAME_H
#define GAME_CAMFRAME_H

#include "game/common.h"

// The blimp view, field-of-view adjustments and camera movement share a way to keep the camera's right,
// up and forward directions perpendicular to one another.

#include <revolution/MTX/vec.h>

// Keep the direction to the camera's right. Rebuild perpendicular up and forward directions of unit length.
static inline void Orthonormalize(ValMatrix* p) {
    RVec3 x;
    RVec3 y;
    RVec3 z;
    x.Set(p->rot.x.x, p->rot.x.y, p->rot.x.z);
    z.Set(p->rot.z.x, p->rot.z.y, p->rot.z.z);
    PSVECCrossProduct(&z, &x, &y);
    PSVECNormalize(&x, &x);
    PSVECNormalize(&y, &y);
    PSVECCrossProduct(&x, &y, &z);
    p->rot.x = x;
    p->rot.y = y;
    p->rot.z = z;
}

#endif
