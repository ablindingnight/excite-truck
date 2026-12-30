#ifndef GAME_VALMATRIX_MUL_H
#define GAME_VALMATRIX_MUL_H

// Poses placed in frames, as header inlines: panelvol.cpp holds the copies of MulRigidMtx and
// CalculateRelativeTransform that the linker kept; gback.cpp holds the copy of ApplyEulerAngles.
#include "game/common.h"
#include "game/math_types.h"
#include "game/mathutil.h"
#include "game/vecmul.h"
#include "game/mat3_inl.h"
#include "game/vec3_inl.h"

// out = the pose a placed in the frame b.
inline void MulRigidMtx(ValMatrix* out, const ValMatrix& a, const ValMatrix* b) {
    TransformPointByMtx(&out->pos, a.pos, b);
    Mat3Mul(&out->rot, &a.rot, &b->rot);
}

// out = the pose a as seen from the frame b.
inline void CalculateRelativeTransform(ValMatrix* out, const ValMatrix& a, const ValMatrix* b) {
    Mat3 t = b->rot;
    t.Transpose();
    Mat3Mul(&out->rot, &a.rot, &t);
    InverseTransformPoint(&out->pos, a.pos, b);
}

// A rotation from three angles: about y, then x, then z.
inline void Mat3SetEulerOuter(Mat3* m, f32 x, f32 y, f32 z) {
    Mat3 t;
    Mat3RotY(m, y);
    Mat3RotX(&t, x);
    Mat3Mul(m, m, &t);
    Mat3RotZ(&t, z);
    Mat3Mul(m, m, &t);
}

// Builds the outer rotation from the vector's three angles in Y, X, Z order.
inline void ApplyEulerAngles(Mat3* out, const ValVec3* a) { Mat3SetEulerOuter(out, a->x, a->y, a->z); }

// Turns m by the angles a around the outer axes (TurnEuler turns around m's own).
inline void TurnOuter(Mat3* m, const ValVec3& a) {
    Mat3 r;
    ApplyEulerAngles(&r, &a);
    Mat3Mul(m, m, &r);
}

// The inverse of a pose: the rotation turned over, the position carried back.
// Input and output must be distinct: translation reads the input rotation after the output transpose.
static inline void Invert(ValMatrix* out, const ValMatrix* m) {
    out->rot = m->rot;
    out->rot.Transpose();
    MulVecT(&out->pos, &m->pos, &m->rot);
    out->pos.x *= -1.0f;
    out->pos.y *= -1.0f;
    out->pos.z *= -1.0f;
}

#endif
