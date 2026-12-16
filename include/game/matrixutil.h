#ifndef GAME_MATRIXUTIL_H
#define GAME_MATRIXUTIL_H

#include "game/rmtx.h"
#include <revolution/MTX/vec.h>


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
