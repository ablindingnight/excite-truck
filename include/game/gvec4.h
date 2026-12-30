#ifndef GAME_GVEC4_H
#define GAME_GVEC4_H
// The game-side 4-float vector that is built from a solver record (mvec4.h's MVec4).
#include "game/mvec4.h"
#include "game/rvec.h"

// Indexable four-float value. Car physics uses it to read grip data and wheel
// radii from MVec4 records.
struct GVec4 {
    // Writes nothing. Car physics fills its wheel vectors later; the garage zeroes its spin vector by memset.
    GVec4(void) {}
    // Passes four scalars to Set in x, y, z, w order. Game code constructs populated vectors from MVec4 instead.
    GVec4(f32 a, f32 b, f32 c, f32 d) { Set(a, b, c, d); }
    // Copies all four components, including w, through Set. No separate GVec4 copy call was found.
    GVec4(const GVec4& v) { Set(v.x, v.y, v.z, v.w); }
    // Stores the four arguments in x, y, z and w order.
    void Set(f32 a, f32 b, f32 c, f32 d) {
        x = a;
        y = b;
        z = c;
        w = d;
    }
    // Builds a four-component vector from an MVec4, copying x, y and z through RVec3 and reading w with W().
    GVec4(MVec4 s) {
        RVec3 p(s.x, s.y, s.z);
        x = p.x;
        y = p.y;
        z = p.z;
        w = s.W();
    }
    // Assigns the first three components through RVec3, takes w from W() and returns this vector by reference.
    GVec4& operator=(MVec4 s) {
        RVec3 p(s.x, s.y, s.z);
        x = p.x;
        y = p.y;
        z = p.z;
        w = s.W();
        return *this;
    }
    // Indexes from x without checking the range and returns a reference that can update the selected component.
    f32& operator[](int i) { return (&x)[i]; }
    f32 x, y, z, w;
};

#endif
