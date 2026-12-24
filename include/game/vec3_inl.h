#ifndef GAME_VEC3_INL_H
#define GAME_VEC3_INL_H

// The vector and frame helpers as header inlines. The linker keeps the first copy of each. Names unproven.
#include <revolution/MTX/vec.h>
#include "game/common.h"
#include "game/math_types.h"
#include "game/vecmul.h"

inline void AddVec3(ValVec3* out, const ValVec3& a, const ValVec3& b) { AddVec(out, &a, &b); }

inline void SubtractVec3(ValVec3* out, const ValVec3& a, const ValVec3& b) {
    out->x = a.x - b.x;
    out->y = a.y - b.y;
    out->z = a.z - b.z;
}

inline void AddScaledVec3(ValVec3* out, const ValVec3& a, const ValVec3& d, f32 k) {
    out->x = a.x + d.x * k;
    out->y = a.y + d.y * k;
    out->z = a.z + d.z * k;
}

inline void ScaleVector(ValVec3* out, const ValVec3& v, f32 s) {
    out->x = v.x * s;
    out->y = v.y * s;
    out->z = v.z * s;
}

inline void CalculateVectorCrossProduct(ValVec3* out, const ValVec3& a, const ValVec3& b) {
    PSVECCrossProduct(&a, &b, out);
}

inline f32 GetVec3SquaredLength(const ValVec3& v) { return PSVECDotProduct(&v, &v); }

// out = v placed in frame m.
inline void TransformPointByMtx(ValVec3* out, const ValVec3& v, const ValMatrix* m) {
    MulVec(out, &v, &m->rot.x);
    AddVec3(out, *out, m->pos);
}

// C name: modeinl.cpp defines InverseTransformPoint with a C name; this inline copy must have the same name, or
// the game ends up with two copies.
extern "C" {
// out = p in m's frame: subtract the origin, then dot with each axis. out may be p.
inline void InverseTransformPoint(ValVec3* out, const ValVec3& p, const ValMatrix* m) {
    const ValVec3& origin = m->pos;
    SubtractVec3(out, p, origin);
    f32 x = Dot3(out->x, m->rot.x.x, out->y, m->rot.x.y, out->z, m->rot.x.z);
    f32 y = Dot3(out->x, m->rot.y.x, out->y, m->rot.y.y, out->z, m->rot.y.z);
    f32 z = Dot3(out->x, m->rot.z.x, out->y, m->rot.z.y, out->z, m->rot.z.z);
    out->x = x;
    out->y = y;
    out->z = z;
}
}

// A point of frame f in its parent's space.
static inline void ToWorld(ValVec3* out, const Vec* in, const ValMatrix* f) {
    MulVecM(out, in, &f->rot);
    out->x += f->pos.x;
    out->y += f->pos.y;
    out->z += f->pos.z;
}

#endif
