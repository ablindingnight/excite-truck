#ifndef GAME_CAMFRAME_H
#define GAME_CAMFRAME_H

#include "game/common.h"
#include "game/camrec.h"  // CamPose

// Camera-frame helpers shared by the camera units (camfov, camstate). A camera keeps its rows at
// +0x58/+0x64/+0x70 (right, up, view axis) and its position at +0x7C.

#include <revolution/MTX/vec.h>

// |x| as a float (a plain (f32)__fabs(x) allocates the compare differently).
static inline f32 AbsF(f32 x) { return __fabs(x); }

struct CsVec : ValVec3 {
    CsVec(void) {}
    CsVec(f32 a, f32 b, f32 c) {
        x = a;
        y = b;
        z = c;
    }
    void Set(f32 a, f32 b, f32 c) {
        x = a;
        y = b;
        z = c;
    }
};

// Rebuilds the camera pose's rows (CamRec::pose, 0x58) as an orthonormal basis that keeps the view axis (row 2).
static inline void Orthonormalize(CamPose* p) {
    CsVec x;
    CsVec y;
    CsVec z;
    x.Set(p->basis[0].x, p->basis[0].y, p->basis[0].z);
    z.Set(p->basis[2].x, p->basis[2].y, p->basis[2].z);
    PSVECCrossProduct(&z, &x, &y);
    PSVECNormalize(&x, &x);
    PSVECNormalize(&y, &y);
    PSVECCrossProduct(&x, &y, &z);
    p->basis[0].x = x.x;
    p->basis[0].y = x.y;
    p->basis[0].z = x.z;
    p->basis[1].x = y.x;
    p->basis[1].y = y.y;
    p->basis[1].z = y.z;
    p->basis[2].x = z.x;
    p->basis[2].y = z.y;
    p->basis[2].z = z.z;
}

#endif
