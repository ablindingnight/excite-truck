#ifndef GAME_VEC3_INL_H
#define GAME_VEC3_INL_H

// The vector and frame helpers as the header inlines they are in the retail build (opt-in per unit, like mat3_inl.h).
//
// A function whose inlined body passes MWCC's 512-unit budget keeps its inner inlines as calls, and the compiler
// then emits their weak copies after it in reverse first-call order (trackmod MultiFacingTMH::Draw, ppsys
// PushPSysFromBox, panelvol ShedPanel). The linker keeps the first copy. Names unproven.
// The PC build keeps plain declarations.
#include <revolution/MTX/vec.h>
#include "game/math_types.h"
#include "game/vecmul.h"
#include "game/rmtx.h"

extern "C" {
#ifdef __MWERKS__
inline void AddVec3(ValVec3* out, const ValVec3* a, const ValVec3* b) { AddVec(out, a, b); }

inline void SubtractVec3(ValVec3* out, const ValVec3* a, const ValVec3* b) { SubVec(out, a, b); }

inline void AddScaledVec3(ValVec3* out, const ValVec3* a, const ValVec3* d, f32 k) {
    out->x = a->x + d->x * k;
    out->y = a->y + d->y * k;
    out->z = a->z + d->z * k;
}

inline void ScaleVector(ValVec3* out, const ValVec3* v, f32 s) {
    out->x = v->x * s;
    out->y = v->y * s;
    out->z = v->z * s;
}

inline f32 GetVec3SquaredLength(const ValVec3* v) { return PSVECDotProduct(v, v); }

// out = v placed in frame m.
inline void TransformPointByMtx(ValVec3* out, const ValVec3& v, const RMtx* m) {
    MulVec(out, &v, &m->rot.x);
    AddVec3(out, out, &m->pos);
}

// out = p in m's frame: subtract the origin, then dot with each axis. out may be p.
inline void InverseTransformPoint(ValVec3* out, const ValVec3* p, const RMtx* m) {
    out->x = p->x - m->pos.x;
    out->y = p->y - m->pos.y;
    out->z = p->z - m->pos.z;
    f32 x = Dot3(out->x, m->rot.x.x, out->y, m->rot.x.y, out->z, m->rot.x.z);
    f32 y = Dot3(out->x, m->rot.y.x, out->y, m->rot.y.y, out->z, m->rot.y.z);
    f32 z = Dot3(out->x, m->rot.z.x, out->y, m->rot.z.y, out->z, m->rot.z.z);
    out->x = x;
    out->y = y;
    out->z = z;
}
#else
void AddVec3(ValVec3* out, const ValVec3* a, const ValVec3* b);
void SubtractVec3(ValVec3* out, const ValVec3* a, const ValVec3* b);
void AddScaledVec3(ValVec3* out, const ValVec3* a, const ValVec3* d, f32 k);
void ScaleVector(ValVec3* out, const ValVec3* v, f32 s);
f32 GetVec3SquaredLength(const ValVec3* v);
void TransformPointByMtx(ValVec3* out, const ValVec3& v, const RMtx* m);
void InverseTransformPoint(ValVec3* out, const ValVec3* p, const RMtx* m);
#endif
}

#endif
