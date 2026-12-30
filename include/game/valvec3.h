#ifndef GAME_VALVEC3_H
#define GAME_VALVEC3_H
// ValVec3 extends Vec. RVec3 adds constructors and Mat3 holds three ValVec3 rows.
// The shared ValMatrix uses Mat3 for rotation and RVec3 for position.

#include <revolution/MTX/vectype.h>
#include "types.h"

// Canonical plain 3-vector built on Revolution SDK Vec (no constructor; used by common.h and
// math_types.h).

extern "C" {
double cos(double x);
double sin(double x);
}

// Three-component value with in-place subtraction and scaled addition.
// The trophy renderer uses one to save the light direction.
struct ValVec3 : Vec {
    // Sets x, y and z from three separate floats.
    void Set(float x_, float y_, float z_) {
        x = x_;
        y = y_;
        z = z_;
    }
    // Copies all three coordinates from another ValVec3.
    void Set(const ValVec3& v) {
        x = v.x;
        y = v.y;
        z = v.z;
    }
    // Subtracts v from this vector in place and returns a reference to the result.
    ValVec3& operator-=(const ValVec3& v) {
        x -= v.x;
        y -= v.y;
        z -= v.z;
        return *this;
    }
    // Adds v times s to this vector.
    void AddScaled(const ValVec3& v, f32 s) {
        x += v.x * s;
        y += v.y * s;
        z += v.z * s;
    }
};

// ValVec3 with constructors and in-place addition, used for local values
// such as the trophy light direction and car forces.
struct RVec3 : ValVec3 {
    // Leaves the components unset.
    RVec3(void) {}
    // Copies all three ValVec3 components into the new RVec3 without normalizing them.
    RVec3(const ValVec3& v) : ValVec3(v) {}
    // Copies the three components of a ValVec3 into this RVec3 and returns it by reference.
    RVec3& operator=(const ValVec3& v) {
        x = v.x;
        y = v.y;
        z = v.z;
        return *this;
    }
    // Initializes x, y and z from a, b and c respectively.
    RVec3(f32 a, f32 b, f32 c) {
        x = a;
        y = b;
        z = c;
    }
    // Adds v to this vector in place and returns a reference to the sum.
    RVec3& operator+=(const ValVec3& v) {
        x += v.x;
        y += v.y;
        z += v.z;
        return *this;
    }
};

// 3x3 rotation/basis matrix stored as three row vectors (x, y, z).
struct Mat3 {
    // The sum of the diagonal (x.x + y.y + z.z).
    float Trace(void) const {
        const Vec* m = &x;
        return m[0].x + m[1].y + m[2].z;
    }
    // Sets a rotation of a radians about the x axis (rows: (1, 0, 0), (0, cos, sin), (0, -sin, cos)).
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
    // Sets a diagonal matrix with the three scales.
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
    // Replaces the matrix with a uniform scale, putting s on all three diagonal entries and zero elsewhere.
    void SetScale(float s) { SetScale(s, s, s); }
    // Sets a rotation of a radians about the y axis (rows: (cos, 0, -sin), (0, 1, 0), (sin, 0, cos)).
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
    // Sets a rotation of a radians about the z axis (rows: (cos, sin, 0), (-sin, cos, 0), (0, 0, 1)).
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
    // Unused factory for an X rotation in radians. Fills a local matrix with SetRotX and returns it.
    static Mat3 RotX(float a) {
        Mat3 m;
        m.SetRotX(a);
        return m;
    }
    // Unused factory for a Z rotation in radians. Fills a local matrix with SetRotZ and returns it.
    static Mat3 RotZ(float a) {
        Mat3 m;
        m.SetRotZ(a);
        return m;
    }
    void SetEuler(float y, float x, float z);
    // Sets the identity matrix.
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
    // Transposes the matrix in place and returns it.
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
    ValVec3 x;  // First row (basis_x when read by key).
    ValVec3 y;  // Second row (basis_y when read by key).
    ValVec3 z;  // Third row (basis_z when read by key).
};

#endif
