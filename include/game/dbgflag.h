#ifndef GAME_DBGFLAG_H
#define GAME_DBGFLAG_H

#include "types.h"
extern u32 gGameFlags;



// True when the option bits `m` are set and the master bit (1) allows them. ball and trail carried identical
// copies; other units wrote the same test out by hand. Name unproven.
inline bool DbgFlag(u32 m) {
    int r = 0;
    if ((gGameFlags & 1) && (gGameFlags & m)) {
        r = 1;
    }
    return r;
}


#endif
