#ifndef GAME_TADDS_H
#define GAME_TADDS_H
// o = a + v * k on any three-field vector types.
#include "types.h"

// Writes a + v * k to o's x, y and z. Each axis reads only its own, so o may also be a or v.
template <class O, class A, class V> static inline void TAddS(O* o, const A* a, const V* v, f32 k) {
    o->x = a->x + v->x * k;
    o->y = a->y + v->y * k;
    o->z = a->z + v->z * k;
}

#endif
