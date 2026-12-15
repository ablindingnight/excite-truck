#ifndef GAME_CAMFRAME_H
#define GAME_CAMFRAME_H

#include "game/common.h"

// Camera-frame helpers shared by the camera units (camfov, camstate). A camera keeps its rows at
// +0x58/+0x64/+0x70 (right, up, view axis) and its position at +0x7C.

#include <revolution/MTX/vec.h>

// |x| as a float (a plain (f32)__fabs(x) allocates the compare differently).
static inline f32 AbsF(f32 x) { return __fabs(x); }

// Rebuilds the camera pose's rows (CamRec::pose, 0x58) as an orthonormal basis that keeps the view axis (row 2).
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
    p->rot.x.x = x.x;
    p->rot.x.y = x.y;
    p->rot.x.z = x.z;
    p->rot.y.x = y.x;
    p->rot.y.y = y.y;
    p->rot.y.z = y.z;
    p->rot.z.x = z.x;
    p->rot.z.y = z.y;
    p->rot.z.z = z.z;
}

#endif
