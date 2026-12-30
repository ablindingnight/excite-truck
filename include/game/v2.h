#ifndef GAME_V2_H
#define GAME_V2_H
// 2D point/vector helpers extending common.h's plain V2 with constructors (V2C; used by arenabnd,
// aicar, aiobst, aiutil and deity).
#include "game/common.h"
#include "game/valvec3.h"
#include <math.h>

// Two-component vector with an XZ projection used by the AI's local and world coordinate transforms.
struct V2C : V2 {
    // Leaves both coordinates unset for the caller to fill, for example from a world position's X and Z.
    V2C(void) {}
    // Copies the supplied 2D point into the V2 base, preserving both coordinates without projecting them.
    V2C(const V2& v) : V2(v) {}
    // Builds a vector from two floats, x then y.
    V2C(f32 ax, f32 ay) {
        x = ax;
        y = ay;
    }
    // Replaces both coordinates of an existing vector with ax and ay.
    void Set(f32 ax, f32 ay) {
        x = ax;
        y = ay;
    }
    // Projects the source onto the x-z plane, storing its z coordinate in y.
    void SetXZ(const ValVec3& v) {
        x = v.x;
        y = v.z;
    }
};

// betarace.cpp holds the copy the linker kept.
inline void SetV2(V2& d, const V2& s) {
    d.x = s.x;
    d.y = s.y;
}

// Rotate a 2D vector in place, preserving x for the second component.
static inline void Rotate2D(V2* v, f32 a) {
    f32 x = v->x;
    f32 c = cos(a);
    f32 s = sin(a);
    v->x = v->x * c - v->y * s;
    v->y = x * s + v->y * c;
}

// Rotate clockwise by a quarter turn.
static inline void Perpendicular(V2* v) {
    f32 t = v->x;
    v->x = v->y;
    v->y = -t;
}

// Returns the squared distance between a and b using only x and y.
template <class A, class B>
static inline f32 DistanceSquared2D(const A& a, const B& b) {
    V2C d(a.x - b.x, a.y - b.y);
    return d.x * d.x + d.y * d.y;
}

// Returns the length of the two-dimensional difference, including the square root.
static inline f32 Distance2D(const V2* a, const V2* b) {
    V2C d(a->x - b->x, a->y - b->y);
    return sqrt(d.x * d.x + d.y * d.y);
}

// The ground-plane point v as a 3D point at height 0 (minworld and placecar carried copies).
template <class O> inline void FromGround(O* o, const V2* v) {
    o->x = v->x;
    o->y = 0.0f;
    o->z = v->y;
}

#endif
