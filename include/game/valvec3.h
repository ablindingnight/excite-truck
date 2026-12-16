#ifndef GAME_VALVEC3_H
#define GAME_VALVEC3_H

#include <revolution/MTX/vectype.h>
#include "types.h"

// The game's canonical plain 3-vector, built on the SDK's Vec (no constructor: copies as a plain struct). common.h, math_types.h (Vec3) and
// plainvec.h (V3, PVec, PVec3, CVec3, BVec, VecP) all use it (vector unification, 2026-11-16). Name unproven.
struct ValVec3 : Vec {
    void Set(float x_, float y_, float z_) {
        x = x_;
        y = y_;
        z = z_;
    }
    void Set(const ValVec3& v) {
        x = v.x;
        y = v.y;
        z = v.z;
    }
    ValVec3& operator-=(const ValVec3& v) {
        x -= v.x;
        y -= v.y;
        z -= v.z;
        return *this;
    }
    void AddScaled(const ValVec3& v, f32 s) {
        x += v.x * s;
        y += v.y * s;
        z += v.z * s;
    }
};

typedef ValVec3 PlainRVec3;

struct RVec3 : PlainRVec3 {
    RVec3(void) {}
    RVec3(const PlainRVec3& v) : PlainRVec3(v) {}
    RVec3& operator=(const PlainRVec3& v) {
        x = v.x;
        y = v.y;
        z = v.z;
        return *this;
    }
    RVec3(f32 a, f32 b, f32 c) {
        x = a;
        y = b;
        z = c;
    }
    RVec3& operator+=(const PlainRVec3& v) {
        x += v.x;
        y += v.y;
        z += v.z;
        return *this;
    }
};


extern "C" {
double cos(double x);
double sin(double x);
}

// The game's 3x3 matrix: three row vectors. Retail copies it a row at a time (RigidBody::Update and Flush), so the rows
// are members of their own and not a float[3][3]; its functions walk the rows through one pointer. Names unproven.
struct Mat3 {
    void SetRotX(float a) {
        Vec* m = &x;
        float c = cos(a);
        float s = sin(a);
        m[0].x = 1.0f;
        m[0].y = 0.0f;
        m[0].z = 0.0f;
        m[1].x = 0.0f;
        m[1].y = c;
        m[1].z = s;
        m[2].x = 0.0f;
        m[2].y = -s;
        m[2].z = c;
    }
    void SetScale(float s) {
        Vec* m = &x;
        m[0].x = s;
        m[0].y = 0.0f;
        m[0].z = 0.0f;
        m[1].x = 0.0f;
        m[1].y = s;
        m[1].z = 0.0f;
        m[2].x = 0.0f;
        m[2].y = 0.0f;
        m[2].z = s;
    }
    void SetScale(float sx, float sy, float sz) {
        Vec* m = &x;
        m[0].x = sx;
        m[0].y = 0.0f;
        m[0].z = 0.0f;
        m[1].x = 0.0f;
        m[1].y = sy;
        m[1].z = 0.0f;
        m[2].x = 0.0f;
        m[2].y = 0.0f;
        m[2].z = sz;
    }
    void SetRotY(float a) {
        Vec* m = &x;
        float c = cos(a);
        float s = sin(a);
        m[0].x = c;
        m[0].y = 0.0f;
        m[0].z = -s;
        m[1].x = 0.0f;
        m[1].y = 1.0f;
        m[1].z = 0.0f;
        m[2].x = s;
        m[2].y = 0.0f;
        m[2].z = c;
    }
    void SetRotZ(float a) {
        Vec* m = &x;
        float c = cos(a);
        float s = sin(a);
        m[0].x = c;
        m[0].y = s;
        m[0].z = 0.0f;
        m[1].x = -s;
        m[1].y = c;
        m[1].z = 0.0f;
        m[2].x = 0.0f;
        m[2].y = 0.0f;
        m[2].z = 1.0f;
    }
    static Mat3 RotX(float a) {
        Mat3 m;
        m.SetRotX(a);
        return m;
    }
    static Mat3 RotZ(float a) {
        Mat3 m;
        m.SetRotZ(a);
        return m;
    }
    void SetEuler(float y, float x, float z);
    void Identity(void) {
        Vec* m = &x;
        m[0].x = 1.0f;
        m[0].y = 0.0f;
        m[0].z = 0.0f;
        m[1].x = 0.0f;
        m[1].y = 1.0f;
        m[1].z = 0.0f;
        m[2].x = 0.0f;
        m[2].y = 0.0f;
        m[2].z = 1.0f;
    }
    Mat3& Transpose(void) {
        Vec* m = &x;
        float t;
        t = m[0].y;
        m[0].y = m[1].x;
        m[1].x = t;
        t = m[0].z;
        m[0].z = m[2].x;
        m[2].x = t;
        t = m[1].z;
        m[1].z = m[2].y;
        m[2].y = t;
        return *this;
    }
    ValVec3 x;
    ValVec3 y;
    ValVec3 z;
};

#endif
