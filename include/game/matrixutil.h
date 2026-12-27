#ifndef GAME_MATRIXUTIL_H
#define GAME_MATRIXUTIL_H
// Camera setup builds perpendicular axes from forward and up directions.
// SetOverheadBasis supplies fixed axes for the overhead camera and map.

#include "game/rmtx.h"
#include <revolution/MTX/vec.h>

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
