#ifndef GAME_BOUND_H
#define GAME_BOUND_H

#include "game/common.h"
#include "game/v2.h"

// A ground-plane boundary polygon (arenabnd.cpp allocates them, tag "arenabnd", from .val nodes via ParseBoundPoints):
// point count, capacity and the (x, z) points, as v2.h V2Cs. Names are guesses.
typedef V2C BoundPt;

struct Bound {
    s32 n;           // offset 0x0
    s32 cap;         // offset 0x4
    BoundPt pts[1];  // offset 0x8
};

struct BoundSet;
extern "C" {
BoundSet* LoadBoundSet(const char* name);
void DeleteBoundSet(BoundSet* set);
int IsPointInBoundSet(BoundSet* set, f32 x, f32 y);
}

#endif
