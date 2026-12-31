#ifndef GAME_DRTEX_H
#define GAME_DRTEX_H

// Low-level GX texture descriptors and texture-pool API (drtex.cpp; used by texture, gx, gndtex, romfont).
#include "game/common.h"
#include "game/gxtex.h"

// Image planes for GXTexDesc. The paletted texture path rebases nonzero offsets from the image.
// TexImage::tex: the texel data (palette indices for C4 and C8); the builders hand it to GX; the ROM font sets it.
// TexImage::pal: the palette (16 or 256 words for C4, C8; the swizzlers swap it); null for the ROM font.
// TexImage::alpha: I4 alpha plane of a format 0x44 texture (1,091 ship); obj2 is built on it.
struct TexImage {
    u32* pal;    // offset 0x0
    u8* tex;     // offset 0x4
    u8* alpha;   // offset 0x8
    u8 padC[0x14];  // romfont clears 0x20 bytes
};

// GXTexDesc::format: the texture header's format code. 0x40-0x4B each reach one GX format (drCreateTexture);
// the codes below 0x40 (0-3, 0x10, 0x11, 0x17) reach the same ones in another way and stay numbers.
enum TexFormat {
    kTexC4 = 0x40,           // GX_TF_C4 with an RGB565 and an IA8 palette
    kTexC8 = 0x41,           // GX_TF_C8, the same
    kTexCmpr = 0x42,         // GX_TF_CMPR
    kTexCmprAlpha = 0x43,    // GX_TF_CMPR; TextureFormatUsesAlpha counts it as alpha
    kTexCmprI4Alpha = 0x44,  // GX_TF_CMPR; its alpha comes from a second, GX_TF_I4 texture, so not counted as alpha
    kTexRGB565 = 0x45,       // GX_TF_RGB565
    kTexRGB5A3 = 0x46,       // GX_TF_RGB5A3
    kTexRGBA8 = 0x47,        // GX_TF_RGBA8
    kTexI4 = 0x48,           // GX_TF_I4
    kTexI8 = 0x49,           // GX_TF_I8
    kTexIA4 = 0x4A,          // GX_TF_IA4
    kTexIA8 = 0x4B           // GX_TF_IA8
};
// Texture descriptor holding the image data pointer, size, format code, level count and wrap mode.
struct GXTexDesc {
    // Texture creation dispatches on the low seven bits of the header format. The ROM font sets 0x48 directly.
    u32 format;      // offset 0x0
    // For raw textures, 3 makes a render target, in MEM2 if that heap has any size. Other modes use supplied data.
    u32 mode;        // offset 0x4
    u32 flags;       // offset 0x8 (never read)
    // Copied into the texture object to select the blend mode when binding a base texture.
    u32 zhint;       // offset 0xC
    // Mask 1 selects S repeat and mask 2 selects T repeat. Clear bits clamp. The alpha texture uses the same settings.
    u32 wrap;        // offset 0x10
    // Depth mode from the texture header. Bits 0 and 1 set test and write flags 4 and 2. Exactly 7 also sets flag 8.
    u32 zmode;       // offset 0x14
    // With mask 2 clear, both filters are forced to nearest, including on the alpha texture. Mask 4 sets flag 0x40.
    u32 texFlags;    // offset 0x18
    // Alpha threshold cached on bind. Ground drawing accepts alpha strictly above the texture's reference value.
    u8 alpha_ref;        // offset 0x1C
    // Mipmapping requires more than two levels. For mipmapped gen_waterd.tex the generic path uses four locally.
    s32 lods;        // offset 0x20
    // Width in texels from the .tex header (512 for the ROM font sheet); every texture builder sizes by it.
    s32 w;           // offset 0x24
    // Height in texels from the .tex header (512 for the ROM font sheet); every texture builder sizes by it.
    s32 h;           // offset 0x28
    // Image with palette, texture and alpha plane slots. The paletted texture fixup resolves offsets within this image.
    TexImage* data;  // offset 0x2C
    // The GXTex slot to fill, from InitializeTextureDescriptor; when 0 the builders take a new slot by name.
    struct GXTex* user;  // offset 0x30
};

void InitializeTextureArray(void);
void FreeTextureMemory(void);
void SwizzlePalettedTexture(GXTexDesc* d, const char* name);
GXTex* drCreateTexture(const GXTexDesc* d, const char* name);
void ReleaseTextureResources(GXTex* t);
int HasFreeTextureSlot(void);
GXTex* LoadTextureHandle(void);
void drReleaseTexture(GXTex* t);
void LoadTextureObject(GXTex* t, int unused);
void LoadEnvironmentMapTexture(GXTex* t);
void drReloadEnvMap(void);
void BindLightmapTexture(GXTex* t);
f32 drGetTextureLodBias(void);
void SetRenderTargetTexture(GXTex* t);
void CopyEfbToRenderTarget(void);
GXTex* GetBoundBaseTexture(void);
void BlendTextures(GXTex* dst, GXTex* a, GXTex* b, f32 t);
void SetTexturePixelI4(GXTex* t, int x, int y, u32 color);
u32 ReadTexturePixel(GXTex* t, int x, int y);

extern GXTex* gBoundEnvMap;
extern GXTex* gBoundLightmapTex;
extern GXTex* gRenderTargetTex;

#endif
