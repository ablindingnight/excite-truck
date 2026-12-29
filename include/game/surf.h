#ifndef GAME_SURF_H
#define GAME_SURF_H

#include "game/common.h"

// A drawable surface resource (drsurf.cpp: magic-checked, byte-swapped and drawn from its display list; gndtex
// batches them as ground models through drSurfSetVtxDesc/drSurfDraw).
struct Surf {
    u32 magic;     // offset 0x0
    u8 pad4[4];
    u8 fmt;        // offset 0x8
    u8 b9;         // offset 0x9
    u8 flags;      // offset 0xA
    u8 dlBlocks;   // offset 0xB
    u32 vfmt;      // offset 0xC
    void* fmtDL;   // offset 0x10
    u32 tevColor;  // offset 0x14
    f32 size;      // offset 0x18, used by NoteTextureDrawSize
    s32 nverts;    // offset 0x1C
    void* verts;   // offset 0x20
    // Secondary vertex attribute array (CLR0, NRM, or TEX1 depending on surface format), relocated from file offset on
    // load.
    void* attr;    // offset 0x24
    void* uv;      // offset 0x28
    u32 dlSize;    // offset 0x2C
    void* dl;      // offset 0x30
    s32 nfacing;   // offset 0x34: facing entries (4 bytes each from 0x38; SwapSurfaceFacingData swaps them)
    f32 off0;      // offset 0x38
    f32 off1;      // offset 0x3C

    u32 VFmt(void) const { return vfmt; }  // Name of the getter unproven
};

#endif
