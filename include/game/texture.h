#ifndef GAME_TEXTURE_H
#define GAME_TEXTURE_H
// texture.cpp: textures by id in the texture list. Names are guesses.
#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

struct GXTex* GetGxTexture(s32 id);
s32 LoadTextureByName(const char* name, s32 key);  // load a texture, or find it if it is already loaded
void gxForgetTexture(s32 id);                      // drop one reference; frees the texture at zero
void DestroyTextureEntry(s32 id);
void BeginRenderTarget(s32 id);
void SetGroundLayerTexture(s32 id, int stage);  // bind texture id (-1: none) to a ground texture stage

#ifdef __cplusplus
}
#endif

#endif
