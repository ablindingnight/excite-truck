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

// The game's 3x3 matrix: its x, y and z rows (it copies a row at a time, as retail does). One class for what used
// to be Mat3 (float m[3][3]), MatRows and Mtx33 (xx..zz). Names unproven.
struct Mat3 {
    void SetRotX(float a) {
        float c = cos(a);
        float s = sin(a);
        x.x = 1.0f;
        x.y = 0.0f;
        x.z = 0.0f;
        y.x = 0.0f;
        y.y = c;
        y.z = s;
        z.x = 0.0f;
        z.y = -s;
        z.z = c;
    }
    void SetScale(float s) {
        x.x = s;
        x.y = 0.0f;
        x.z = 0.0f;
        y.x = 0.0f;
        y.y = s;
        y.z = 0.0f;
        z.x = 0.0f;
        z.y = 0.0f;
        z.z = s;
    }
    void SetRotY(float a) {
        float c = cos(a);
        float s = sin(a);
        x.x = c;
        x.y = 0.0f;
        x.z = -s;
        y.x = 0.0f;
        y.y = 1.0f;
        y.z = 0.0f;
        z.x = s;
        z.y = 0.0f;
        z.z = c;
    }
    void SetRotZ(float a) {
        float c = cos(a);
        float s = sin(a);
        x.x = c;
        x.y = s;
        x.z = 0.0f;
        y.x = -s;
        y.y = c;
        y.z = 0.0f;
        z.x = 0.0f;
        z.y = 0.0f;
        z.z = 1.0f;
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
    // Through row pointers, as bonemgr's code stores them (field stores schedule differently).
    void Identity(void) {
        struct Row {
            float x, y, z;
        };
        Row* r = (Row*)this;
        r[0].x = 1.0f;
        r[0].y = 0.0f;
        r[0].z = 0.0f;
        r[1].x = 0.0f;
        r[1].y = 1.0f;
        r[1].z = 0.0f;
        r[2].x = 0.0f;
        r[2].y = 0.0f;
        r[2].z = 1.0f;
    }
    Mat3& Transpose(void) {
        float t;
        t = x.y;
        x.y = y.x;
        y.x = t;
        t = x.z;
        x.z = z.x;
        z.x = t;
        t = y.z;
        y.z = z.y;
        z.y = t;
        return *this;
    }
    ValVec3 x;
    ValVec3 y;
    ValVec3 z;
};

#endif
