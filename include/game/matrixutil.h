#ifndef GAME_MATRIXUTIL_H
#define GAME_MATRIXUTIL_H

#include "game/rmtx.h"
#include <revolution/MTX/vec.h>

// The existing six-scalar dot product (modeinl owns the kept weak copy).
// Forward declaration for the weak Dot body; its inline header would define that body twice.
f32 Dot(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f);

// Alias-safe 3x3 product used by camera shake, morph effects and Euler rotations.
static inline void MultiplyMat3(Mat3* pd, const Mat3* pa, const Mat3* pb) {
    Mat3& d = *pd;
    const Mat3& a = *pa;
    const Mat3& b = *pb;
    if (pd == pa || pd == pb) {
        f32 t00 = Dot(b.x.x, a.x.x, b.y.x, a.x.y, b.z.x, a.x.z);
        f32 t10 = Dot(b.x.x, a.y.x, b.y.x, a.y.y, b.z.x, a.y.z);
        f32 t20 = Dot(b.x.x, a.z.x, b.y.x, a.z.y, b.z.x, a.z.z);
        f32 t01 = Dot(b.x.y, a.x.x, b.y.y, a.x.y, b.z.y, a.x.z);
        f32 t11 = Dot(b.x.y, a.y.x, b.y.y, a.y.y, b.z.y, a.y.z);
        f32 t21 = Dot(b.x.y, a.z.x, b.y.y, a.z.y, b.z.y, a.z.z);
        f32 t02 = Dot(b.x.z, a.x.x, b.y.z, a.x.y, b.z.z, a.x.z);
        f32 t12 = Dot(b.x.z, a.y.x, b.y.z, a.y.y, b.z.z, a.y.z);
        f32 t22 = Dot(b.x.z, a.z.x, b.y.z, a.z.y, b.z.z, a.z.z);
        d.x.x = t00;
        d.y.x = t10;
        d.z.x = t20;
        d.x.y = t01;
        d.y.y = t11;
        d.z.y = t21;
        d.x.z = t02;
        d.y.z = t12;
        d.z.z = t22;
    } else {
        d.x.x = Dot(b.x.x, a.x.x, b.y.x, a.x.y, b.z.x, a.x.z);
        d.y.x = Dot(b.x.x, a.y.x, b.y.x, a.y.y, b.z.x, a.y.z);
        d.z.x = Dot(b.x.x, a.z.x, b.y.x, a.z.y, b.z.x, a.z.z);
        d.x.y = Dot(b.x.y, a.x.x, b.y.y, a.x.y, b.z.y, a.x.z);
        d.y.y = Dot(b.x.y, a.y.x, b.y.y, a.y.y, b.z.y, a.y.z);
        d.z.y = Dot(b.x.y, a.z.x, b.y.y, a.z.y, b.z.y, a.z.z);
        d.x.z = Dot(b.x.z, a.x.x, b.y.z, a.x.y, b.z.z, a.x.z);
        d.y.z = Dot(b.x.z, a.y.x, b.y.z, a.y.y, b.z.z, a.y.z);
        d.z.z = Dot(b.x.z, a.z.x, b.y.z, a.z.y, b.z.z, a.z.z);
    }
}

static inline void SetIdentityMatrix(f32 m[4][3]) {
    m[0][0] = 1.0f;
    m[0][1] = 0.0f;
    m[0][2] = 0.0f;
    m[1][0] = 0.0f;
    m[1][1] = 1.0f;
    m[1][2] = 0.0f;
    m[2][0] = 0.0f;
    m[2][1] = 0.0f;
    m[2][2] = 1.0f;
    m[3][0] = 0.0f;
    m[3][1] = 0.0f;
    m[3][2] = 0.0f;
}

// Set just the three axes. Some frames already have a position.
template <class V> static inline void SetIdentityBasis(V* rows) {
    rows[0].x = 1.0f;
    rows[0].y = 0.0f;
    rows[0].z = 0.0f;
    rows[1].x = 0.0f;
    rows[1].y = 1.0f;
    rows[1].z = 0.0f;
    rows[2].x = 0.0f;
    rows[2].y = 0.0f;
    rows[2].z = 1.0f;
}

template <class V> static inline void SetIdentityMatrix(V* rows, V& origin) {
    SetIdentityBasis(rows);
    origin.x = 0.0f;
    origin.y = 0.0f;
    origin.z = 0.0f;
}

// Rebuild an orthonormal basis from a forward direction and an up vector.
static inline void OrthonormalizeBasis(Mat3& basis, const ValVec3& up) {
    RVec3 right;
    RVec3 newUp;
    RVec3 fwd;

    PSVECCrossProduct(&up, &basis.z, &basis.x);
    PSVECCrossProduct(&basis.z, &basis.x, &basis.y);
    right.Set(basis.x.x, basis.x.y, basis.x.z);
    fwd.Set(basis.z.x, basis.z.y, basis.z.z);
    PSVECCrossProduct(&fwd, &right, &newUp);
    PSVECNormalize(&right, &right);
    PSVECNormalize(&newUp, &newUp);
    PSVECCrossProduct(&right, &newUp, &fwd);
    basis.x = right;
    basis.y = newUp;
    basis.z = fwd;
}

// Look straight down with the world Z axis pointing up on screen.
static inline void SetOverheadBasis(Mat3& basis) {
    basis.x.x = 1.0f;
    basis.x.y = 0.0f;
    basis.x.z = 0.0f;
    basis.y.x = 0.0f;
    basis.y.y = 0.0f;
    basis.y.z = 1.0f;
    basis.z.x = 0.0f;
    basis.z.y = -1.0f;
    basis.z.z = 0.0f;
}

#endif
