#ifndef GAME_TEXTURE_H
#define GAME_TEXTURE_H
// Texture IDs, render targets and the texture cache. Map drawing can allocate
// a target here. Optional texture helpers use -2 for a missing or released texture.

struct TTHeader;
// texture.cpp: textures by id in the texture list.
#include <types.h>

// Defined in res.cpp. achview and betarace use it to check for optional resources.
int ResourceExists(const char* name);
void InitializeTextureList(void);
void ReleaseTextureList(void);
struct GXTex* GetGxTexture(s32 id);
s32 LoadTextureByName(const char* name, s32 key);  // load a texture, or find it if it is already loaded
s32 LoadTextureResourceHeader(const char* name, TTHeader* res);
s32 LoadTextureKind(const char* name, s32 kind);
void gxForgetTexture(s32 id);                      // drop one reference; frees the texture at zero
void ClearBoundTexture(void);
void BindTexture(s32 id);
void SetGroundLayerTexture(s32 id, int stage);  // bind texture id (-1: none) to a ground texture stage
const char* GetTextureName(s32 id);
void SetTextureName(s32 id, const char* name);
void SetTexturePriorities(s32 id, u8 priority, u8 priority2);
int HasTextureZHint(s32 id);
int GetTexturePriority(s32 id);
int GetTexturePriority2(s32 id);
s32 CreateRenderTargetTexture(int w, int h, int unused, u32 flags);
void DestroyTextureEntry(s32 id);
void BeginRenderTarget(s32 id);
void EndRenderTarget(s32 id);
void SetRenderTexture(s32 id);
void SetTextureSizeScale(int w, f32 tanHalfFov);
void NoteTextureDrawSize(s32 id, f32 dist, f32 scale);
void TouchTexture(s32 id);
void ResetTextureCacheStats(void);
void SetTextureCacheEnabled(int on);
int IsTextureCacheEnabled(void);
int HasFreeMipLoads(void);
void UpdateTextureCache(void);

// A missing optional texture uses the engine's -2 handle.
static inline s32 LoadOptionalTexture(const char* name) {
    return name && ResourceExists(name) ? LoadTextureByName(name, 0) : -2;
}

// Releases the optional texture and sets its handle to -2 unless it was already missing.
static inline void ForgetOptionalTexture(s32* tex) {
    if (*tex != -2) {
        gxForgetTexture(*tex);
        *tex = -2;
    }
}

#endif
