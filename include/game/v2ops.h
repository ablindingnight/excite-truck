#ifndef GAME_V2OPS_H
#define GAME_V2OPS_H
// 2D vector arithmetic through pointers (boostman, xlobj). The linker kept aiutil's copies of NormalizeVector,
// CalculateVectorDifference, ScaleVector2f, AddVector2D and CalculateDistanceSquared; boostman's of AddScaled and Dot.
#include "game/v2.h"
#include "game/dot3.h"

// Scales both components in place by the reciprocal length without checking for a zero vector.
inline void NormalizeVector(V2* v) {
    f32 inv = 1.0f / sqrt(v->x * v->x + v->y * v->y);
    v->x *= inv;
    v->y *= inv;
}

// Computes both components of a minus b before writing the result to r.
inline void CalculateVectorDifference(V2* r, const V2* a, const V2* b) {
    f32 x = a->x - b->x;
    f32 y = a->y - b->y;
    r->x = x;
    r->y = y;
}

// Returns dir . (p - origin). For a unit direction this is the signed distance along dir from origin.
inline f32 ProjectFromOrigin(const V2* dir, const V2* p, const V2* origin) {
    V2 d;
    CalculateVectorDifference(&d, p, origin);
    return Dot2D(dir->x, dir->y, d.x, d.y);
}

// Multiplies both components of a by s before writing the result to r.
inline void ScaleVector2f(V2* r, const V2* a, f32 s) {
    f32 x = a->x * s;
    f32 y = a->y * s;
    r->x = x;
    r->y = y;
}

// Adds a and b component by component before writing either sum to r.
inline void AddVector2D(V2* r, const V2* a, const V2* b) {
    f32 x = a->x + b->x;
    f32 y = a->y + b->y;
    r->x = x;
    r->y = y;
}

// Returns the sum of the squared x and y differences without taking a square root.
inline f32 CalculateDistanceSquared(const V2* a, const V2* b) {
    V2C d(a->x - b->x, a->y - b->y);
    return d.x * d.x + d.y * d.y;
}

// Computes a plus s times b in both dimensions before writing to r.
inline void AddScaled(V2* r, const V2* a, f32 s, const V2* b) {
    f32 x = a->x + b->x * s;
    f32 y = a->y + b->y * s;
    r->x = x;
    r->y = y;
}

// Returns the 2D dot product of the pointed-to vectors, pairing x with x and y with y.
inline f32 Dot(const V2* a, const V2* b) {
    return Dot2D(a->x, a->y, b->x, b->y);
}

#endif
