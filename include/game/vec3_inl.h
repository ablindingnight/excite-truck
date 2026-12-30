#ifndef GAME_VEC3_INL_H
#define GAME_VEC3_INL_H

// The vector and frame helpers as header inlines. The linker keeps the first copy of each.
#include <revolution/MTX/vec.h>
#include "game/common.h"
#include "game/math_types.h"
#include "game/vecmul.h"

// Writes the three component sums through out. The output may be either input.
inline void AddVec3(ValVec3* out, const ValVec3& a, const ValVec3& b) { AddVec(out, &a, &b); }

// Writes a minus b to out, component by component.
inline void SubtractVec3(ValVec3* out, const ValVec3& a, const ValVec3& b) {
    out->x = a.x - b.x;
    out->y = a.y - b.y;
    out->z = a.z - b.z;
}

// Writes a plus k times d to out in all three dimensions.
inline void AddScaledVec3(ValVec3* out, const ValVec3& a, const ValVec3& d, f32 k) {
    out->x = a.x + d.x * k;
    out->y = a.y + d.y * k;
    out->z = a.z + d.z * k;
}

// Multiplies each component of v by s and writes the result to out.
inline void ScaleVector(ValVec3* out, const ValVec3& v, f32 s) {
    out->x = v.x * s;
    out->y = v.y * s;
    out->z = v.z * s;
}

// Passes a then b to PSVECCrossProduct with out as the destination, preserving the operand order.
inline void CalculateVectorCrossProduct(ValVec3* out, const ValVec3& a, const ValVec3& b) {
    PSVECCrossProduct(&a, &b, out);
}

// Computes the vector's dot product with itself, giving squared length without a square root.
inline f32 GetVec3SquaredLength(const ValVec3& v) { return PSVECDotProduct(&v, &v); }

// out = v placed in frame m.
inline void TransformPointByMtx(ValVec3* out, const ValVec3& v, const ValMatrix* m) {
    MulVec(out, &v, &m->rot.x);
    AddVec3(out, *out, m->pos);
}

// out = p in m's frame: subtract the origin, then dot with each axis. out may be p.
// modeinl.cpp holds the copy of this function that the game keeps.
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

// A point of frame f in its parent's space.
static inline void ToWorld(ValVec3* out, const Vec* in, const ValMatrix* f) {
    MulVecM(out, in, &f->rot);
    out->x += f->pos.x;
    out->y += f->pos.y;
    out->z += f->pos.z;
}

#endif
