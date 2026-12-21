#ifndef GAME_GNDTEX_H
#define GAME_GNDTEX_H
// gndtex.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct TVtx;
struct GXTex;

struct Surf;

extern "C" {
void SetGroundTextureSlot(int i, GXTex* t);
void BeginGroundDraw(void);
void EndGroundDraw(void);
void BeginGroundMaterial(int prepass);
void EndGroundMaterial(void);
void BeginXLObjectFans(void);
void EndXLObjectFans(void);
void BeginVertexStrips(void);
void EndVertexStrips(void);
void BeginOceanMaterial(s32 tex);
void EndOceanMaterial(void);
void BeginGroundModelBatch(Surf* model, s32 tex);
void EndGroundModelBatch(void);
void DrawGroundModel(Surf* model, const ValMatrix* xf, f32 alpha);
void EndWaterMaterial(void);
void DrawWaterGeometry(TVtx* verts, int n, const u16* idx, int count);
void DrawGroundLayer(void* verts, int nverts, const u16* idx, int n, int first, int layer);
void DrawGroundFansAlpha(void* verts, int nverts, const u16* idx, int n);
void* GroundAllocDrawData(u32 size);
void BeginWaterMaterial(s32 target, s32 ind, f32 scale, f32 uvScale, s32 tex, u32 color);
void DrawXLObjectFans(void* verts, int nverts, const u16* idx, int n);
void DrawVertexStrip(void* verts, int nverts, const u16* idx, int n);
}

#endif

