#ifndef GAME_V2_H
#define GAME_V2_H
// A 2D point/vector (track-plane x and z, screen x and y). One declaration for every unit (port ODR work,
// 2026-11-16): V2 (common.h) is the plain ctor-less form most units copy word by word; V2C adds the constructors the units
// that build V2 values need (idealline, arenabnd), with the same layout.
#include "game/common.h"
#include "game/valvec3.h"
#include <math.h>

struct V2C : V2 {
    V2C(void) {}
    V2C(const V2& v) : V2(v) {}
    V2C(f32 ax, f32 ay) {
        x = ax;
        y = ay;
    }
    void Set(f32 ax, f32 ay) {
        x = ax;
        y = ay;
    }
    void SetXZ(const ValVec3& v) {
        x = v.x;
        y = v.z;
    }
};

// betarace.cpp holds the copy the linker kept. Helper name unproven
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

// Return the starting vertex of the longest side. Ties keep the first side in order 2, 0, 1.
static inline int LongestTriangleSide(const V2* points) {
    V2 e;
    f32 best;
    f32 dy;
    f32 dx;
    int k = 2;
    {
        V2 d;
        f32 firstY = points[2].y - points[0].y;
        f32 firstX = points[2].x - points[0].x;
        d.x = firstX;
        d.y = firstY;
        best = d.x * d.x + d.y * d.y;
    }
    for (int edge = 0; edge < 2; edge++) {
        dy = points[edge].y - points[edge + 1].y;
        dx = points[edge].x - points[edge + 1].x;
        e.x = dx;
        e.y = dy;
        f32 len = e.x * e.x + e.y * e.y;
        if (len > best) {
            best = len;
            k = edge;
        }
    }
    return k;
}

// Rotate clockwise by a quarter turn.
static inline void Perpendicular(V2* v) {
    f32 t = v->x;
    v->x = v->y;
    v->y = -t;
}

template <class A, class B>
static inline f32 DistanceSquared2D(const A& a, const B& b) {
    V2C d(a.x - b.x, a.y - b.y);
    return d.x * d.x + d.y * d.y;
}

static inline f32 Distance2D(const V2* a, const V2* b) {
    V2C d(a->x - b->x, a->y - b->y);
    return sqrt(d.x * d.x + d.y * d.y);
}

// The ground-plane point v as a 3D point at height 0 (minworld and placecar carried copies). Helper name unproven
template <class O> inline void FromGround(O* o, const V2* v) {
    o->x = v->x;
    o->y = 0.0f;
    o->z = v->y;
}

#endif
