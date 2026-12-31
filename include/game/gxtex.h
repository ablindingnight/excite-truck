#ifndef GAME_GXTEX_H
#define GAME_GXTEX_H

#include "game/common.h"
#include <revolution/GX/GXTypes.h>
#include <revolution/GX/GXTexture.h>

// A loaded GX texture slot (drtex.cpp: texture object(s), palettes, data and heap bookkeeping). gndtex binds them
// for the ground layers and reads alphaRef for its alpha compare.
struct GXTex {
    // 32-byte name. For gen_waterd.tex (case-insensitive) with lods > 2, create_generic_texture forces max LOD 3.
    char name[32];      // offset 0x0
    // Occupies a texture slot until release. Allocation clears the first free record before setting this byte.
    u8 used;            // offset 0x20
    // The GX texture object drtex builds (format, size, wrap, filter and LOD); drawing binds it by address.
    GXTexObj obj;       // offset 0x24
    u8 pad44[0x20];
    // RGB565 palette loaded into slot 0. Its entry count also controls palette conversion on flush.
    GXTlutObj tlut;     // offset 0x64
    // RGB565 palette for the base texture. Environment maps and lightmaps reject textures with a palette.
    u16* lut;           // offset 0x70
    // Bytes to flush for the RGB565 palette, two per entry. The alpha palette has its own byte count.
    u32 lutSize;        // offset 0x74
    // Second texture object for alpha. Uses TLUT 1 with the indexed image or a separate I4 plane.
    GXTexObj obj2;      // offset 0x78
    u8 pad98[0x20];
    // IA8 palette for the second indexed texture. An alpha bind with a second table loads it into slot 1.
    GXTlutObj tlut2;    // offset 0xB8
    // IA8 companion palette. LoadTextureObject binds it to table 1 when hasAlpha is set and this pointer is present.
    u16* lut2;          // offset 0xC4
    // Bytes to flush after refreshing the alpha palette. Sixteen entries take 32 bytes and 256 take 512.
    u32 lut2Size;       // offset 0xC8
    // Selects obj2 for alpha on texture map 1 or environment map 4. Lightmaps reject it.
    u8 hasAlpha;        // offset 0xCC
    // Texel data, set by the texture builders from the image; DCFlushRange writes dataSize bytes of it to memory.
    void* data;         // offset 0xD0
    // Byte count for flushing texture data. CI4 and CMPR use half the width times the height.
    u32 dataSize;       // offset 0xD4
    // Original palette borrowed from the image. Flushing converts it again into color and alpha tables.
    u32* srcPal;        // offset 0xD8
    // Sets the blend mode on base texture bind, after updating render flags and before installing the alpha cutoff.
    u32 zhint;          // offset 0xDC
    // Replaces render mask 0x14E. zmode 7 sets bit 3, which selects two passes when gGroundModelBatching is off.
    u32 flags;          // offset 0xE0
    u8 alphaRef;        // offset 0xE4: alpha-compare reference (gndtex)
    // Allocation owned by a mode 3 render target. Release frees this pointer and clears it.
    void* heap;         // offset 0xE8
    // Latest texture or ground layer bind frame. Release compares it with the last finished frame before waiting.
    u32 lastFrame;      // offset 0xEC
    // Counts binds on both texture paths. Zero skips the frame wait when releasing texture resources.
    u32 uses;           // offset 0xF0
};

// gx.cpp: bind a texture as the indirect (bump) map with a u/v scale matrix.
void SetIndirectTexture(GXTex* tex, f32 u, f32 v, int scale);

#endif
