#ifndef GAME_MODEL_H
#define GAME_MODEL_H
// model.cpp loads models and manages instances, remaps, bone commands and the draw queue.
// The inline UnloadModelHandle releases an instance and resets its handle.

struct Remap;
// model.cpp's functions that other files call, as it defines them.
#include "game/common.h"

struct ModelInfo;
struct BoneCmd;

void InitializeModelBuffers(void);
void mrModelEnd(void);
void mrModelFixup(ModelInfo* info, const char* name);
ModelInfo* LoadModelInfo(const char* name);
void ReleaseModelInfo(ModelInfo* model);
ModelInfo* GetModelInfo(s32 i);
void mrModelUnload(s32 i);
s32 GetOrCreateModelInstance(const char* name, ModelInfo* model, s32 inst, const char* prefix);
void BuildModelDisplayLists(ModelInfo* model);
void FreeModelPrims(ModelInfo* model);
s32 mrModelLoad(const char* name, s32 inst, const char* prefix);
void ReleaseModel(s32 i);
void mrModelDraw(s32 i);
void DrawModelMasked(s32 i, const ValMatrix* frame, u32 bone_command, u32 mask);
void DrawWholeModel(s32 i, const ValMatrix* frame);
void DrawModelWithMask(s32 i, u32 mask);
void DrawModelWithTexture(s32 i, const ValMatrix* frame, s32 tex);
void mrSetBillboardBoneVectors(const ValMatrix* frame);
void UseLightSetForFrame(const ValMatrix* frame);
void UseDefaultLightSet(void);
void GetModelBounds(s32 i, f32* minX, f32* maxX, f32* minY, f32* maxY, f32* minZ, f32* maxZ);
void GetModelBox(s32 i, f32* box);
f32 GetModelRadius(s32 i);
u32 ParseHexMask(const char* name);
void AddModelRemaps(const Remap* src, int count);
void ClearTextureRemaps(void);
const char* GetModelName(s32 i);
void BeginModelQueue(void);
void DrawAllTexPriorities(void);
void DrawModelPriority(int pri);
void mrDrawFinalPriority(void);
void SetModelMirrored(u8 on);
void DrawModelShadowVolume(s32 i, const ValMatrix* frame, u32 mask, f32 t);
// Draws a model with its textures scrolled by (a, b), only what is within range of the camera.
void mrDrawScrollingModelInRange(s32 i, const ValMatrix* frame, s32 cull_mode, f32 a, f32 b, f32 range);
void mrSetWaterWavePeriod(f32);
void mrSetWaterWaveAmplitude(f32);
void OnDashboardGaugesInitialized(void);

// C name: still an address name (fn_XXXXXXXX); it can switch once it has a real name.
extern "C" {
void fn_802C8218(int on);
}

BoneCmd* mrCreateTextureScrollCommand(f32 a, f32 b, f32 c);
BoneCmd* mrCreateBoneVectorCommand(int start, const ValVec3* bone_vectors, int n);
// A bone-vector command with words (NewBoneVectorCmdWithWords), passed as DrawModelMasked's bone_command.
BoneCmd* mrCreateBoneVectorWordCommand(int start, const ValVec3* bone_vectors, int n, int wstart, const u32* words,
                                       int word_count);
BoneCmd* NewBoneFrameCmd(int start, const ValMatrix* bone_frames, int n);

// Unloads the model instance and resets its handle to -1 unless it was already -1.
static inline void UnloadModelHandle(s32* inst) {
    if (*inst != -1) {
        mrModelUnload(*inst);
        *inst = -1;
    }
}

#endif

