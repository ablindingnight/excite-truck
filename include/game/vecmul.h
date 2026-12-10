#ifndef GAME_VECMUL_H
#define GAME_VECMUL_H
// Row vector times the first three rows of a matrix held as an array of vectors (out = in * m), on any
// three-field vector types, safe when out aliases in, and the plain
// three-float setter. The particle and light units carried identical copies (MulVec, SetVec); one definition for
// the port (aids audit 3, 2026-11-17: each unit converted only where code-identical).
#include <revolution/MTX/mtxtypes.h>
#include "game/mathutil.h"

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
// The product with the transposed matrix (out = m * in), same matrix form. drsurf, gx, mlist and sphcoll carried
// identical copies (MulVecR, MulVecT).
/* Helper name unproven */
template <class O, class I, class M> static inline void MulVecT(O* out, const I* in, const M* m) {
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
/* Helper name unproven */
static inline void SetVec(Vec* v, f32 x, f32 y, f32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

#endif
