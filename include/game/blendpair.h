#ifndef GAME_BLENDPAIR_H
#define GAME_BLENDPAIR_H
// A source and a destination blend factor packed in one half-word; gx.cpp unpacks them for GXSetBlendMode.
#include <revolution/GX/GXTypes.h>
#include "types.h"

/* Helper name unproven */
static inline u16 BlendPair(int src, int dst) { return (src << 8) | dst; }

#endif
