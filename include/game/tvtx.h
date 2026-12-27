#ifndef GAME_TVTX_H
#define GAME_TVTX_H
// TVtx holds position, colour and texture coordinates together.
// The triangle strip builder fills one record per vertex.

#include "game/common.h"
#include "game/valvec3.h"

// A textured, coloured vertex (0x18), as mrDrawIndexedColorTriangles and the strip drawing take it.
struct TVtx {
    ValVec3 pos;  // offset 0x0
    u32 color;    // offset 0xC: ARGB (DrawColVtxTriangles turns it to RGBA); DrawWaterGeometry's vertices hold RGBA
    f32 u, v;     // offset 0x10
};

#endif
