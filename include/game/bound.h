#ifndef GAME_BOUND_H
#define GAME_BOUND_H
// NewBound allocates a ground-plane polygon inline.
// arenabnd.cpp loads sets of polygons and tests whether a point lies inside the set.

#include "game/common.h"
#include "game/mem.h"
#include "game/v2.h"

// A ground-plane boundary polygon (arenabnd.cpp allocates them, tag "arenabnd", from .val nodes via ParseBoundPoints):
// point count, capacity and the (x, z) points, as v2.h V2Cs.
typedef V2C BoundPt;

// Counted boundary with room for a variable number of points. The arena
// loader builds it for point and car containment tests.
struct Bound {
    // Points in use: "bound0", "bound1" ... up to the first missing or bad one; 0 when fewer than 3 are good.
    s32 n;           // offset 0x0
    // Starts at the allocation count. Parsing shrinks it to the accepted point count, or zero for fewer than three.
    s32 cap;         // offset 0x4
    // The n (x, z) points, inline: the block is sized for cap of them (NewBound; parsing shrinks it).
    BoundPt pts[1];  // offset 0x8
};

struct BoundSet;

BoundSet* LoadBoundSet(const char* name);
void DeleteBoundSet(BoundSet* s);
int IsPointInBoundSet(BoundSet* s, f32 x, f32 y);

// Allocates an outline with room for n points and marks all of them as used.
inline Bound* NewBound(s32 n) {
    Bound* bound = (Bound*)MemAlloc("arenabnd", n * sizeof(bound->pts[0]) + 8);
    bound->cap = n;
    bound->n = n;
    return bound;
}

#endif
