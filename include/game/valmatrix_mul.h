#ifndef GAME_VALMATRIX_MUL_H
#define GAME_VALMATRIX_MUL_H

// The vector and frame helpers (panelvol.cpp and modeinl.cpp keep their copies). The inputs are const references:
// boneset UpdateBoneTransforms matches only that way. vec3_inl.h gives them their inline bodies. Names unproven.
#include "game/common.h"
#include "game/math_types.h"
#include "game/mathutil.h"

extern "C" {
void AddVec3(ValVec3* out, const ValVec3& a, const ValVec3& b);
void SubtractVec3(ValVec3* out, const ValVec3& a, const ValVec3& b);
void AddScaledVec3(ValVec3* out, const ValVec3& a, const ValVec3& d, f32 k);
void ScaleVector(ValVec3* out, const ValVec3& v, f32 s);
f32 GetVec3SquaredLength(const ValVec3& v);
void TransposeMat3(Mat3* m);  // in place (interlude.cpp)
void TransformPointByMtx(ValVec3* out, const ValVec3& v, const ValMatrix* m);
void InverseTransformPoint(ValVec3* out, const ValVec3& p, const ValMatrix* m);
}

// out = pose a placed in frame f: the position through TransformPointByMtx, the rotation through Mat3Mul.
// The same two lines stood written out in fifteen places. Name unproven.
inline void MulPose(ValMatrix* out, const ValMatrix* a, const ValMatrix* f) {
    TransformPointByMtx(&out->pos, a->pos, f);
    Mat3Mul(&out->rot, &a->rot, &f->rot);
}

// The product with the transposed matrix, as in vecmul.h; gx needs the pointer by reference, sphcoll's calls need
// vecmul.h's form. Spelling unproven.
static inline void MulVecT(ValVec3* out, const ValVec3* in, const Mat3* const& m) {
    if (out == in) {
        f32 x = Dot3(in->x, m->x.x, in->y, m->x.y, in->z, m->x.z);
        f32 y = Dot3(in->x, m->y.x, in->y, m->y.y, in->z, m->y.z);
        f32 z = Dot3(in->x, m->z.x, in->y, m->z.y, in->z, m->z.z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m->x.x, in->y, m->x.y, in->z, m->x.z);
        out->y = Dot3(in->x, m->y.x, in->y, m->y.y, in->z, m->y.z);
        out->z = Dot3(in->x, m->z.x, in->y, m->z.y, in->z, m->z.z);
    }
}

// The inverse of a pose: the rotation turned over, the position carried back. Name unproven.
// Input and output must be distinct: translation reads the input rotation after the output transpose.
static inline void Invert(ValMatrix* out, const ValMatrix* m) {
    out->rot = m->rot;
    out->rot.Transpose();
    MulVecT(&out->pos, &m->pos, &m->Mat());
    out->pos.x *= -1.0f;
    out->pos.y *= -1.0f;
    out->pos.z *= -1.0f;
}

#endif
