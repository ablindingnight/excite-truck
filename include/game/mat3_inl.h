#ifndef GAME_MAT3_INL_H
#define GAME_MAT3_INL_H

// Mat3Mul as the header inline it is in the retail build (opt-in per unit until every caller is converted).
//
// Proof that it is an inline: drivmod ComputeRiderBonePoses / DrawDriverModel and interlude ApplyInterludeCamera contain its whole body
// expanded in place, with the eighteen 6-argument dot products left as calls to the weak Dot__Fffffff. That is what
// MWCC does with an expanded inline whose size estimate is over its nested-inline budget (512 units; this body
// measures 527): the body is expanded, but nothing it calls is. racing.cpp holds the copy the linker kept
// (Mat3RotZ, Mat3Mul, Mat3RotX, Mat3RotY after Mat3FromEuler = reverse first-use order of weak copies).
//
// What it means for callers: an inline body that calls Mat3Mul is itself over the budget, so every inline it uses
// stays a call (the "nothing is inlined here" functions: achview's trophy Update and Draw). No dont_inline or
// inline_max_size pragma is needed. See FACTS.md "2026-11-17 (fable-rules2)".
//
// Units that include this get a weak copy of Mat3Mul after its first caller; the linker drops it for racing.cpp's.
// The PC build keeps the plain declaration in math_types.h (one definition, in racing.cpp).
#include "game/math_types.h"

#ifdef __MWERKS__
// The 6-argument dot product: modeinl holds the kept weak copy (Dot__Fffffff).
inline f32 Dot(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f) { return a * b + c * d + e * f; }

inline void Mat3Mul(Mat3* out, const Mat3* a, const Mat3* b) {
    if (out == a || out == b) {
        f32 m00 = Dot(b->x.x, a->x.x, b->y.x, a->x.y, b->z.x, a->x.z);
        f32 m10 = Dot(b->x.x, a->y.x, b->y.x, a->y.y, b->z.x, a->y.z);
        f32 m20 = Dot(b->x.x, a->z.x, b->y.x, a->z.y, b->z.x, a->z.z);
        f32 m01 = Dot(b->x.y, a->x.x, b->y.y, a->x.y, b->z.y, a->x.z);
        f32 m11 = Dot(b->x.y, a->y.x, b->y.y, a->y.y, b->z.y, a->y.z);
        f32 m21 = Dot(b->x.y, a->z.x, b->y.y, a->z.y, b->z.y, a->z.z);
        f32 m02 = Dot(b->x.z, a->x.x, b->y.z, a->x.y, b->z.z, a->x.z);
        f32 m12 = Dot(b->x.z, a->y.x, b->y.z, a->y.y, b->z.z, a->y.z);
        f32 m22 = Dot(b->x.z, a->z.x, b->y.z, a->z.y, b->z.z, a->z.z);
        out->x.x = m00;
        out->y.x = m10;
        out->z.x = m20;
        out->x.y = m01;
        out->y.y = m11;
        out->z.y = m21;
        out->x.z = m02;
        out->y.z = m12;
        out->z.z = m22;
    } else {
        out->x.x = Dot(b->x.x, a->x.x, b->y.x, a->x.y, b->z.x, a->x.z);
        out->y.x = Dot(b->x.x, a->y.x, b->y.x, a->y.y, b->z.x, a->y.z);
        out->z.x = Dot(b->x.x, a->z.x, b->y.x, a->z.y, b->z.x, a->z.z);
        out->x.y = Dot(b->x.y, a->x.x, b->y.y, a->x.y, b->z.y, a->x.z);
        out->y.y = Dot(b->x.y, a->y.x, b->y.y, a->y.y, b->z.y, a->y.z);
        out->z.y = Dot(b->x.y, a->z.x, b->y.y, a->z.y, b->z.y, a->z.z);
        out->x.z = Dot(b->x.z, a->x.x, b->y.z, a->x.y, b->z.z, a->x.z);
        out->y.z = Dot(b->x.z, a->y.x, b->y.z, a->y.y, b->z.z, a->y.z);
        out->z.z = Dot(b->x.z, a->z.x, b->y.z, a->z.y, b->z.z, a->z.z);
    }
}
#endif

// Turns m by the euler angles e (applied first). Its Mat3Mul stays a call: this body is over the budget described
// above, which is why units that expand Mat3Mul elsewhere still call it at their "FromEuler, then Mul" lines
// (xraysusp DrawXraySuspensionSide: identical with this helper, 234 rows off with the two lines written out).
// cardmg already had it under this name. Name unproven.
inline void TurnEuler(Mat3* m, const Vec3& e) {
    Mat3 r;
    Mat3FromEuler(&r, e);
    Mat3Mul(m, &r, m);
}

#endif
