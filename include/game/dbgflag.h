#ifndef GAME_DBGFLAG_H
#define GAME_DBGFLAG_H
// Simulation code uses DbgFlag to check options in gGameFlags.
// Bit zero must be set along with at least one bit from the requested mask.

#include "types.h"

extern u32 gGameFlags;

// True when the option bits `m` are set and the master bit (1) allows them. ball and trail carried identical
// copies; other units wrote the same test out by hand.
inline bool DbgFlag(u32 m) {
    return (gGameFlags & 1) && (gGameFlags & m);
}

#endif
