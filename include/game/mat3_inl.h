#ifndef GAME_MAT3_INL_H
#define GAME_MAT3_INL_H

// Mat3Mul as a header inline. math_types.h includes this file everywhere.
//
// It is large: an inline function that calls it is no longer inlined itself (achview's trophy Update and Draw).
//
// Units that include this get a weak copy of Mat3Mul after its first caller; the linker drops it for racing.cpp's.
#include "game/math_types.h"

#include "game/dot.h"

// Sets the matrix to an X rotation by angle a in radians, keeping the first row at (1, 0, 0).
inline void Mat3RotX(Mat3* m, f32 a) { m->SetRotX(a); }

// Sets a Y rotation in radians, with negative sine in the X row and positive sine in the Z row.
inline void Mat3RotY(Mat3* m, f32 a) { m->SetRotY(a); }

// Writes a Z rotation in radians, leaving the Z axis fixed and rotating the X and Y rows.
inline void Mat3RotZ(Mat3* m, f32 a) { m->SetRotZ(a); }

// Multiplies the two matrices, saving all nine results before writing if the output is either input.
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

// Turns m by the Euler angles e (applied first).
inline void TurnEuler(Mat3* m, const Vec& e) {
    Mat3 r;
    Mat3FromEuler(&r, e);
    Mat3Mul(m, &r, m);
}

#endif
