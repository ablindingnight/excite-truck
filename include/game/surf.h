#ifndef GAME_SURF_H
#define GAME_SURF_H

#include "game/common.h"

// A drawable surface resource (drsurf.cpp: magic-checked, byte-swapped and drawn from its display list; gndtex
// batches them as ground models through drSurfSetVtxDesc/drSurfDraw).
struct Surf {
    // Primitive tag. The surface check accepts NDL2 only. Tree triangle counting also recognizes SIND.
    u32 magic;     // offset 0x0
    u8 pad4[4];
    // Draw format. Y morph switches to 0x1B if every vertex has bone index A of 0x4C or 0x4D and index B of zero.
    u8 fmt;        // offset 0x8
    // List lookup includes this byte. Drawing tests only the masked vertex format before rebinding.
    u8 b9;         // offset 0x9
    // Bits 3 and 4 set lighting and lightmap. Bit 2 selects tevColor. Bits 0 and 1 set mode except in 0x10 and 0x12.
    u8 flags;      // offset 0xA
    // Fixup divides the GX list length by 32. Drawing converts the count back to bytes for GXCallDisplayList.
    u8 dlBlocks;   // offset 0xB
    // The display list cache matches the full word and b9. Binding compares only this word with mask 0x300000 cleared.
    u32 vfmt;      // offset 0xC
    // Looked up by format and b9. Drawing calls this list in 32-byte blocks only when the masked format changes.
    void* fmtDL;   // offset 0x10
    // With flag 4 set, a change to this color marks TEV register 2 for an update.
    u32 tevColor;  // offset 0x14
    f32 size;      // offset 0x18, used by NoteTextureDrawSize
    // Vertex count for skinning and the temporary draw arrays. The display list has its own byte count.
    s32 nverts;    // offset 0x1C
    // Source positions. Skinning can bind transformed points or fall back to these vertices if allocation fails.
    void* verts;   // offset 0x20
    // Secondary vertex attribute array (CLR0, NRM, or TEX1 depending on surface format), relocated from file offset on
    // load.
    void* attr;    // offset 0x24
    // Texture coordinates for TEX0. The distance fade adds its offset to a temporary copy before drawing.
    void* uv;      // offset 0x28
    // Byte count passed with dl to GXCallDisplayList, even when the draw path builds new vertex arrays.
    u32 dlSize;    // offset 0x2C
    // Display list shared by the draw paths. FixupVertexSurf converts the file offset after fixing the vertex arrays.
    void* dl;      // offset 0x30
    s32 nfacing;   // offset 0x34: facing entries (4 bytes each from 0x38; SwapSurfaceFacingData swaps them)
    // Format 0x14 would shift matrix 3 along X by this amount. No US model uses that format.
    f32 off0;      // offset 0x38
    // Unused in US models. Format 0x14 would shift matrix 6 along X. Format 0x1A could swap this second facing word.
    f32 off1;      // offset 0x3C

    u32 VFmt(void) const { return vfmt; }  // Name of the getter unproven
};

#endif
