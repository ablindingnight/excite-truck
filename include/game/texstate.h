#ifndef GAME_TEXSTATE_H
#define GAME_TEXSTATE_H

#include "game/common.h"

// The cached texture/TEV state (gGxTexState, defined in gx.cpp; drsurf also sets it).
struct TexState {
    u8 dirty;   // offset 0x0
    s32 mode;   // offset 0x4
    // Base texture has separate alpha. Selects the map 1 alpha stage or the matching indirect setup.
    u8 base2;   // offset 0x8
    // Surface flag 0x10 adds a map 3 lightmap stage unless alpha-only wins. Colored triangles clear this request.
    u8 lmap;    // offset 0x9
    // This stays zero, so the environment stage skips the alpha option.
    u8 envA;    // offset 0xA
    u8 env_has_alpha;      // offset 0xB
    // DrawSurfWaves switches coordinate 0 from the identity to texture matrix 0 for the wave draw.
    u8 texMtx;  // offset 0xC
    // Set while water uses map 2 for ripples. Water takes the next free coordinate and clears this flag afterward.
    u8 ind;     // offset 0xD
};

extern TexState gGxTexState;

#endif
