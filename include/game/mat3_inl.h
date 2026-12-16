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
// The PC build gets it everywhere: math_types.h includes this file there.
#include "game/math_types.h"

#include "game/dot.h"

extern "C" void TransposeMat3(Mat3* m);  // in place (interlude.cpp)

inline void Mat3RotX(Mat3* m, f32 a) { m->SetRotX(a); }

inline void Mat3RotY(Mat3* m, f32 a) { m->SetRotY(a); }

inline void Mat3RotZ(Mat3* m, f32 a) { m->SetRotZ(a); }

inline void Mat3Mul(Mat3* o, const Mat3* ma, const Mat3* mb) {
    Vec* out = &o->x;
    const Vec* a = &ma->x;
    const Vec* b = &mb->x;
    if (out == a || out == b) {
        f32 m00 = Dot(b[0].x, a[0].x, b[1].x, a[0].y, b[2].x, a[0].z);
        f32 m10 = Dot(b[0].x, a[1].x, b[1].x, a[1].y, b[2].x, a[1].z);
        f32 m20 = Dot(b[0].x, a[2].x, b[1].x, a[2].y, b[2].x, a[2].z);
        f32 m01 = Dot(b[0].y, a[0].x, b[1].y, a[0].y, b[2].y, a[0].z);
        f32 m11 = Dot(b[0].y, a[1].x, b[1].y, a[1].y, b[2].y, a[1].z);
        f32 m21 = Dot(b[0].y, a[2].x, b[1].y, a[2].y, b[2].y, a[2].z);
        f32 m02 = Dot(b[0].z, a[0].x, b[1].z, a[0].y, b[2].z, a[0].z);
        f32 m12 = Dot(b[0].z, a[1].x, b[1].z, a[1].y, b[2].z, a[1].z);
        f32 m22 = Dot(b[0].z, a[2].x, b[1].z, a[2].y, b[2].z, a[2].z);
        out[0].x = m00;
        out[1].x = m10;
        out[2].x = m20;
        out[0].y = m01;
        out[1].y = m11;
        out[2].y = m21;
        out[0].z = m02;
        out[1].z = m12;
        out[2].z = m22;
    } else {
        out[0].x = Dot(b[0].x, a[0].x, b[1].x, a[0].y, b[2].x, a[0].z);
        out[1].x = Dot(b[0].x, a[1].x, b[1].x, a[1].y, b[2].x, a[1].z);
        out[2].x = Dot(b[0].x, a[2].x, b[1].x, a[2].y, b[2].x, a[2].z);
        out[0].y = Dot(b[0].y, a[0].x, b[1].y, a[0].y, b[2].y, a[0].z);
        out[1].y = Dot(b[0].y, a[1].x, b[1].y, a[1].y, b[2].y, a[1].z);
        out[2].y = Dot(b[0].y, a[2].x, b[1].y, a[2].y, b[2].y, a[2].z);
        out[0].z = Dot(b[0].z, a[0].x, b[1].z, a[0].y, b[2].z, a[0].z);
        out[1].z = Dot(b[0].z, a[1].x, b[1].z, a[1].y, b[2].z, a[1].z);
        out[2].z = Dot(b[0].z, a[2].x, b[1].z, a[2].y, b[2].z, a[2].z);
    }
}

// out = a times the inverse of the rotation b (its transpose). Name unproven.
inline void Mat3MulInv(Mat3* out, const Mat3* a, const Mat3* b) {
    Mat3 t = *b;
    TransposeMat3(&t);
    Mat3Mul(out, a, &t);
}

// Turns m by the Euler angles e (applied first). A direct expansion at DrawXraySuspensionSide changed CodeWarrior
// output in a matching-build test; this does not prove the original helper boundary. Name unproven.
inline void TurnEuler(Mat3* m, const Vec3& e) {
    Mat3 r;
    Mat3FromEuler(&r, e);
    Mat3Mul(m, &r, m);
}

#endif
