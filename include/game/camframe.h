#ifndef GAME_CAMFRAME_H
#define GAME_CAMFRAME_H

#include "game/common.h"

// Camera-frame helper shared by the camera units (blimpcam, camfov, camstate). A camera keeps its rows at
// +0x58/+0x64/+0x70 (right, up, view axis) and its position at +0x7C.

#include <revolution/MTX/vec.h>

// Rebuilds the camera pose's rows (CamRec::pose, 0x58) as an orthonormal basis that keeps the right axis (row 0).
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
