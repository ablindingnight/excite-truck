#ifndef GAME_VALMATRIX_MUL_H
#define GAME_VALMATRIX_MUL_H

#include "game/common.h"
#include "game/math_types.h"

// panelvol.cpp: out = v placed in frame m (v * m.basis + m.origin).
extern "C" void TransformPointByMtx(ValVec3* out, const ValVec3* v, const ValMatrix* m);

// out = pose a placed in frame f: the position through TransformPointByMtx, the rotation through Mat3Mul.
// The same two lines stood written out in animstream and boneset. Name unproven.
inline void MulPose(ValMatrix* out, const ValMatrix* a, const ValMatrix* f) {
    TransformPointByMtx(&out->origin, &a->origin, f);
    Mat3Mul(&out->basis, &a->basis, &f->basis);
}

#endif
