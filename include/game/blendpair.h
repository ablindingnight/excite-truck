#ifndef GAME_BLENDPAIR_H
#define GAME_BLENDPAIR_H
// A source and a destination blend factor packed in one half-word; gx.cpp unpacks them for GXSetBlendMode.
#include <revolution/GX/GXTypes.h>
#include "types.h"

// Shifts src left eight bits and ORs in dst without masking it, returning the low 16 bits.
static inline u16 BlendPair(int src, int dst) { return (src << 8) | dst; }

static const u16 kBlendNone = BlendPair(GX_BL_ONE, GX_BL_ZERO);
static const u16 kBlendAlpha = BlendPair(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
static const u16 kBlendAdd = BlendPair(GX_BL_SRCALPHA, GX_BL_ONE);

#endif
