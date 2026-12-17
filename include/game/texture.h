#ifndef GAME_TEXTURE_H
#define GAME_TEXTURE_H

struct TTHeader;
// texture.cpp: textures by id in the texture list. Names are guesses.
#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

// Resource lookup used by optional texture loading (res.cpp).
int ResourceExists(const char* name);

struct GXTex* GetGxTexture(s32 id);
s32 LoadTextureByName(const char* name, s32 key);  // load a texture, or find it if it is already loaded
void gxForgetTexture(s32 id);                      // drop one reference; frees the texture at zero
void DestroyTextureEntry(s32 id);
void BeginRenderTarget(s32 id);
void SetGroundLayerTexture(s32 id, int stage);  // bind texture id (-1: none) to a ground texture stage

#ifdef __cplusplus
}
#endif

// A missing optional texture uses the engine's -2 handle.
static inline s32 LoadOptionalTexture(const char* name) {
    return name && ResourceExists(name) ? LoadTextureByName(name, 0) : -2;
}

static inline void ForgetOptionalTexture(s32* tex) {
    if (*tex != -2) {
        gxForgetTexture(*tex);
        *tex = -2;
    }
}

extern "C" s32 CreateRenderTargetTexture(int w, int h, int unused, u32 flags);

extern "C" void SetTexturePriorities(s32 id, u8 priority, u8 priority2);

extern "C" void SetTextureCacheEnabled(int on);

#ifdef __cplusplus
extern "C" {
#endif

int GetTexturePriority(s32 id);
int GetTexturePriority2(s32 id);
int HasTextureZHint(s32 id);
void NoteTextureDrawSize(s32 id, f32 dist, f32 scale);
void BindTexture(s32 id);
void ClearBoundTexture(void);
void EndRenderTarget(s32 id);
const char* GetTextureName(s32 id);
s32 LoadTextureResourceHeader(const char* name, TTHeader* res);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
int HasFreeMipLoads(void);
void InitializeTextureList(void);
int IsTextureCacheEnabled(void);
s32 LoadTextureKind(const char* name, s32 kind);
void ReleaseTextureCache(void);
void ResetTextureCacheStats(void);
void SetRenderTexture(s32 id);
void SetTextureName(s32 id, const char* name);
void SetTextureSizeScale(int w, f32 fov);
void TouchTexture(s32 id);
void UpdateTextureCache(void);
#ifdef __cplusplus
}
#endif

#endif
