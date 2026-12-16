#ifndef GAME_VALUEBINDING_H
#define GAME_VALUEBINDING_H
// A named value bound to an ArtAnimManager animation element. type: 1 text, 2 int (model mapping), 3 int/signal (dst),
// 4 model name, 5 scale (xform), as LoadArtAnim looks them up; a table ends with gBindingEnd.
#include "game/common.h"

struct ValueBinding {
    s32 type;          // offset 0x0
    const char* name;  // offset 0x4
    const void* ptr;         // offset 0x8
};

/* Helper name unproven */
static inline ValueBinding Bind(s32 t, const char* n, const void* p) {
    ValueBinding b;
    b.type = t;
    b.name = n;
    b.ptr = p;
    return b;
}

extern const ValueBinding gBindingEnd;

#endif
