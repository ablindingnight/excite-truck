#ifndef GAME_V2OPS_H
#define GAME_V2OPS_H
// 2D vector arithmetic through pointers (boostman, xlobj). The linker kept aiutil's copies of the first five and
// boostman's of AddScaled and Dot. Names unproven.
#include "game/v2.h"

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
    f32 x;
    f32 y;
    y = b->y;
    x = b->x;
    return a->x * x + a->y * y;
}

#endif
