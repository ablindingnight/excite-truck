#ifndef GAME_VALMATRIX_MUL_H
#define GAME_VALMATRIX_MUL_H

// The vector and frame helpers (panelvol.cpp and modeinl.cpp keep their copies). The inputs are const references:
// boneset UpdateBoneTransforms matches only that way. vec3_inl.h gives them their inline bodies. Names unproven.
#include "game/common.h"
#include "game/math_types.h"
#include "game/mathutil.h"
#include "game/vecmul.h"

extern "C" {
void AddVec3(ValVec3* out, const ValVec3& a, const ValVec3& b);
void SubtractVec3(ValVec3* out, const ValVec3& a, const ValVec3& b);
void AddScaledVec3(ValVec3* out, const ValVec3& a, const ValVec3& d, f32 k);
void ScaleVector(ValVec3* out, const ValVec3& v, f32 s);
f32 GetVec3SquaredLength(const ValVec3& v);
void TransposeMat3(Mat3* m);  // in place (interlude.cpp)
void TransformPointByMtx(ValVec3* out, const ValVec3& v, const ValMatrix* m);
void InverseTransformPoint(ValVec3* out, const ValVec3& p, const ValMatrix* m);
void ApplyEulerAngles(Mat3* out, const ValVec3* a);  // a rotation from three angles (gback.cpp)
}

// out = pose a placed in frame f: the position through TransformPointByMtx, the rotation through Mat3Mul.
// The same two lines stood written out in fifteen places. Name unproven.
inline void MulPose(ValMatrix* out, const ValMatrix* a, const ValMatrix* f) {
    TransformPointByMtx(&out->pos, a->pos, f);
    Mat3Mul(&out->rot, &a->rot, &f->rot);
}

// Turns m by the angles a around the outer axes (TurnEuler turns around m's own). Name unproven.
inline void TurnOuter(Mat3* m, const ValVec3& a) {
    Mat3 r;
    ApplyEulerAngles(&r, &a);
    Mat3Mul(m, m, &r);
}

// The inverse of a pose: the rotation turned over, the position carried back. Name unproven.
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
