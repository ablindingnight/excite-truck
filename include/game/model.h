#ifndef GAME_MODEL_H
#define GAME_MODEL_H
// model.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void mrModelUnload(s32 i);
s32 mrModelLoad(const char* name, s32 inst, const char* prefix);
void GetModelBox(s32 i, f32* box);
void mrModelDraw(s32 i);
void BeginModelQueue(void);
void DrawAllTexPriorities(void);
void mrSetBillboardBoneVectors(const f32* bone_vectors);
void GetModelBounds(s32 i, f32* a, f32* b, f32* c, f32* d, f32* e, f32* g);
u32 ParseHexMask(char* name);
void fn_802C7AD4(void);

#ifdef __cplusplus
}
#endif

static inline void UnloadModelHandle(s32* inst) {
    if (*inst != -1) {
        mrModelUnload(*inst);
        *inst = -1;
    }
}

#endif
