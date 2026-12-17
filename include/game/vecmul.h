#ifndef GAME_VECMUL_H
#define GAME_VECMUL_H
// Row vector times the first three rows of a matrix held as an array of vectors (out = in * m), on any
// three-field vector types, safe when out aliases in, and the plain
// three-float setter. The particle and light units carried identical copies (MulVec, SetVec); one definition for
// the port (aids audit 3, 2026-11-17: each unit converted only where code-identical).
#include <revolution/MTX/vectype.h>
#include "game/mathutil.h"
#include "game/valvec3.h"

/* Helper name unproven */
template <class O, class I, class M> static inline void MulVec(O* out, const I* in, const M* m) {
    if (out == in) {
        f32 x = Dot3(in->x, m[0].x, in->y, m[1].x, in->z, m[2].x);
        f32 y = Dot3(in->x, m[0].y, in->y, m[1].y, in->z, m[2].y);
        f32 z = Dot3(in->x, m[0].z, in->y, m[1].z, in->z, m[2].z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m[0].x, in->y, m[1].x, in->z, m[2].x);
        out->y = Dot3(in->x, m[0].y, in->y, m[1].y, in->z, m[2].y);
        out->z = Dot3(in->x, m[0].z, in->y, m[1].z, in->z, m[2].z);
    }
}

// The same product for a matrix whose rows are the members x, y, z (Mat3, Mtx33, RMat33 and the units' own
// frames). Eleven units carried identical copies, each under the name MulVec (night lane B, 2026-12-09).
/* Helper name unproven */
template <class O, class I, class M> static inline void MulVecM(O* out, const I* in, const M* m) {
    if (out == in) {
        f32 x = Dot3(in->x, m->x.x, in->y, m->y.x, in->z, m->z.x);
        f32 y = Dot3(in->x, m->x.y, in->y, m->y.y, in->z, m->z.y);
        f32 z = Dot3(in->x, m->x.z, in->y, m->y.z, in->z, m->z.z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m->x.x, in->y, m->y.x, in->z, m->z.x);
        out->y = Dot3(in->x, m->x.y, in->y, m->y.y, in->z, m->z.y);
        out->z = Dot3(in->x, m->x.z, in->y, m->y.z, in->z, m->z.z);
    }
}
// The same product with the matrix by reference, used for text and background placement in widgets.cpp.
/* Helper name unproven */
template <class O, class I> static inline void MulVecM(O* out, const I* in, const Mat3& m) {
    if (out == in) {
        f32 x = Dot3(in->x, m.x.x, in->y, m.y.x, in->z, m.z.x);
        f32 y = Dot3(in->x, m.x.y, in->y, m.y.y, in->z, m.z.y);
        f32 z = Dot3(in->x, m.x.z, in->y, m.y.z, in->z, m.z.z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m.x.x, in->y, m.y.x, in->z, m.z.x);
        out->y = Dot3(in->x, m.x.y, in->y, m.y.y, in->z, m.z.y);
        out->z = Dot3(in->x, m.x.z, in->y, m.y.z, in->z, m.z.z);
    }
}

// The product with the transposed matrix (out = m * in), same matrix form. drsurf, gx, mlist and sphcoll carried
// identical copies (MulVecR, MulVecT).
/* Helper name unproven */
template <class O, class I, class M> static inline void MulVecT(O* out, const I* in, const M* m) {
    const Vec* r = &m->x;
    if (out == in) {
        f32 x = Dot3(in->x, r[0].x, in->y, r[0].y, in->z, r[0].z);
        f32 y = Dot3(in->x, r[1].x, in->y, r[1].y, in->z, r[1].z);
        f32 z = Dot3(in->x, r[2].x, in->y, r[2].y, in->z, r[2].z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, r[0].x, in->y, r[0].y, in->z, r[0].z);
        out->y = Dot3(in->x, r[1].x, in->y, r[1].y, in->z, r[1].z);
        out->z = Dot3(in->x, r[2].x, in->y, r[2].y, in->z, r[2].z);
    }
}
/* Helper name unproven */
static inline void SetVec(Vec* v, f32 x, f32 y, f32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

static inline void SetVec(f32* v, f32 x, f32 y, f32 z) {
    v[0] = x;
    v[1] = y;
    v[2] = z;
}

template <class V>
static inline void CopyVec(V* d, const V* s) {
    d->x = s->x;
    d->y = s->y;
    d->z = s->z;
}

static inline void AddVec(Vec* out, const Vec* a, const Vec* b) {
    out->x = a->x + b->x;
    out->y = a->y + b->y;
    out->z = a->z + b->z;
}

static inline void SubVec(Vec* out, const Vec* a, const Vec* b) {
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
}

static inline void ScaleVec(Vec* o, const Vec* v, f32 k) {
    o->x = v->x * k;
    o->y = v->y * k;
    o->z = v->z * k;
}

// Row vector times a flat, row-major 3x3 rotation. The vector may be rotated in place.
template <class V> static inline void RotateVector(V* out, const f32* m, const V* v) {
    if (out == v) {
        f32 x = Dot3(v->x, m[0], v->y, m[3], v->z, m[6]);
        f32 y = Dot3(v->x, m[1], v->y, m[4], v->z, m[7]);
        f32 z = Dot3(v->x, m[2], v->y, m[5], v->z, m[8]);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(v->x, m[0], v->y, m[3], v->z, m[6]);
        out->y = Dot3(v->x, m[1], v->y, m[4], v->z, m[7]);
        out->z = Dot3(v->x, m[2], v->y, m[5], v->z, m[8]);
    }
}

// Dot the vector with each row before overwriting it.
template <class V, class Row> static inline void MulVecTSelf(V* v, const Row* m) {
    f32 x = Dot3(v->x, m[0].x, v->y, m[0].y, v->z, m[0].z);
    f32 y = Dot3(v->x, m[1].x, v->y, m[1].y, v->z, m[1].z);
    f32 z = Dot3(v->x, m[2].x, v->y, m[2].y, v->z, m[2].z);
    v->x = x;
    v->y = y;
    v->z = z;
}

#endif
