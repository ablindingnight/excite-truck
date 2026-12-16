#ifndef GAME_GNDTEX_H
#define GAME_GNDTEX_H
// gndtex.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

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

#endif
extern "C" void BeginGroundMaterial(int prepass);

