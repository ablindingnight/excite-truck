#ifndef GAME_GNDTEX_H
#define GAME_GNDTEX_H
// gndtex.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
struct WVert;
struct GXTex;
#endif

struct Surf;

#ifdef __cplusplus
extern "C" {
#endif

void BeginGroundDraw(void);
void EndGroundDraw(void);
void BeginGroundModelBatch(Surf* model, s32 tex);
void EndGroundModelBatch(void);
void DrawGroundModel(Surf* model, const ValMatrix* xf, f32 alpha);

#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void BeginOceanMaterial(s32 tex);
void BeginVertexStrips(void);
void BeginXLObjectFans(void);
void DrawWaterGeometry(WVert* verts, int n, const u16* idx, int count);
void EndGroundMaterial(void);
void EndOceanMaterial(void);
void EndVertexStrips(void);
void EndWaterMaterial(void);
void EndXLObjectFans(void);
void SetGroundTextureSlot(int i, GXTex* t);
#ifdef __cplusplus
}
#endif

#endif
extern "C" void BeginGroundMaterial(int prepass);

