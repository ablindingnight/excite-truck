#ifndef GAME_DRTEX_H
#define GAME_DRTEX_H
#include "game/common.h"
#include "game/gxtex.h"

struct TexImage {
    u32* pal;    // offset 0x0
    u8* tex;     // offset 0x4
    u8* alpha;   // offset 0x8
    u8 padC[0x14];  // romfont clears 0x20 bytes
};

struct GXTexDesc {
    u32 format;      // offset 0x0
    u32 mode;        // offset 0x4
    u32 flags;       // offset 0x8
    u32 zhint;       // offset 0xC
    u32 wrap;        // offset 0x10
    u32 wrapT;       // offset 0x14
    u32 mips;        // offset 0x18
    u8 alpha_ref;        // offset 0x1C
    s32 lods;        // offset 0x20
    s32 w;           // offset 0x24
    s32 h;           // offset 0x28
    TexImage* data;  // offset 0x2C
    struct GXTex* user;  // offset 0x30
};

#ifdef __cplusplus
extern "C" {
#endif

void LoadEnvironmentMapTexture(GXTex* t);
void BindLightmapTexture(GXTex* t);
void ReleaseTextureResources(GXTex* t);
GXTex* drCreateTexture(const GXTexDesc* d, const char* name);
void SetTexturePixelI4(GXTex* t, int x, int y, u32 color);
GXTex* GetBoundBaseTexture(void);
GXTex* LoadTextureHandle(void);
int HasFreeTextureSlot(void);
void drReleaseTexture(GXTex* t);
void SwizzlePalettedTexture(GXTexDesc* d, const char* name);

void BlendTextures(GXTex* dst, GXTex* a, GXTex* b, f32 t);
void CopyEfbToRenderTarget(void);
void FreeTextureMemory(void);
void InitializeTextureArray(void);
void LoadTextureObject(GXTex* t, int unused);
u32 ReadTexturePixel(GXTex* t, int x, int y);
void SetRenderTargetTexture(GXTex* t);
f32 drGetTextureLodBias(void);
void drReloadEnvMap(void);

#ifdef __cplusplus
}
#endif

#endif
