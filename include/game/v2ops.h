#ifndef GAME_V2OPS_H
#define GAME_V2OPS_H
// 2D vector arithmetic through pointers (boostman, xlobj). The linker kept aiutil's copies of NormalizeVector,
// CalculateVectorDifference, ScaleVector2f, AddVector2D and CalculateDistanceSquared; boostman's of AddScaled and Dot.
#include "game/v2.h"
#include "game/dot3.h"

inline void NormalizeVector(V2* v) {
    f32 inv = 1.0f / sqrt(v->x * v->x + v->y * v->y);
    v->x *= inv;
    v->y *= inv;
}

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

inline void ScaleVector2f(V2* r, const V2* a, f32 s) {
    f32 x = a->x * s;
    f32 y = a->y * s;
    r->x = x;
    r->y = y;
}

inline void AddVector2D(V2* r, const V2* a, const V2* b) {
    f32 x = a->x + b->x;
    f32 y = a->y + b->y;
    r->x = x;
    r->y = y;
}

inline f32 CalculateDistanceSquared(const V2* a, const V2* b) {
    V2C d(a->x - b->x, a->y - b->y);
    return d.x * d.x + d.y * d.y;
}

inline void AddScaled(V2* r, const V2* a, f32 s, const V2* b) {
    f32 x = a->x + b->x * s;
    f32 y = a->y + b->y * s;
    r->x = x;
    r->y = y;
}

inline f32 Dot(const V2* a, const V2* b) {
    return Dot2D(a->x, a->y, b->x, b->y);
}

#endif
