#ifndef GAME_MODEL_H
#define GAME_MODEL_H

struct Remap;
// model.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct ModelInfo;

#ifdef __cplusplus
extern "C" {
#endif

ModelInfo* LoadModelInfo(const char* name);
void ReleaseModelInfo(ModelInfo* model);
ModelInfo* GetModelInfo(s32 i);
void mrModelFixup(ModelInfo* info, const char* name);
void BuildModelDisplayLists(ModelInfo* model);
void FreeModelPrims(ModelInfo* model);
s32 GetOrCreateModelInstance(const char* name, ModelInfo* model, s32 inst, const char* prefix);
void ReleaseModel(s32 i);

void mrModelUnload(s32 i);
s32 mrModelLoad(const char* name, s32 inst, const char* prefix);
void GetModelBox(s32 i, f32* box);
void mrModelDraw(s32 i);
void DrawModelMasked(s32 i, const ValMatrix* mtx, u32 mat, u32 mask);
void DrawModelShadowVolume(s32 i, const ValMatrix* frame, u32 mask, f32 t);
void DrawWholeModel(s32 i, const ValMatrix* frame);
void DrawModelWithTexture(s32 i, const ValMatrix* frame, s32 tex);
// Draws a model with its textures scrolled by (a, b), only what is within range of the camera.
void mrDrawScrollingModelInRange(s32 i, const ValMatrix* frame, s32 cull_mode, f32 a, f32 b, f32 range);
void BeginModelQueue(void);
void DrawAllTexPriorities(void);
void mrSetBillboardBoneVectors(const ValMatrix* frame);
void GetModelBounds(s32 i, f32* a, f32* b, f32* c, f32* d, f32* e, f32* g);
u32 ParseHexMask(const char* name);
void mrDrawFinalPriority(void);

#ifdef __cplusplus
}
#endif

static inline void UnloadModelHandle(s32* inst) {
    if (*inst != -1) {
        mrModelUnload(*inst);
        *inst = -1;
    }
}

#ifdef __cplusplus
extern "C" {
#endif

void ClearTextureRemaps(void);
const char* GetModelName(s32 i);
void DrawModelPriority(int pri);
f32 GetModelRadius(s32 i);
void InitializeModelBuffers(void);
void AddModelRemaps(const Remap* src, int count);
void DrawModelWithMask(s32 i, u32 mask);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void UseDefaultLightSet(void);
void UseLightSetForFrame(const ValMatrix* frame);
void mrModelEnd(void);
void mrSetWaterWaveAmplitude(f32);
void mrSetWaterWavePeriod(f32);
#ifdef __cplusplus
}
#endif

#endif
extern "C" void SetModelMirrored(u8 on);

