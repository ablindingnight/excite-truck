#ifndef GAME_STUB15_H
#define GAME_STUB15_H
// stub15.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void FinishMListBatches(void);
void OnDrawWorldFocus(void);
u8* AllocMListDL(s32);
void FinishMListDL(s32);
void drSetWaterWavePeriod(void);
void drSetWaterWaveAmplitude(void);
void SetModelClip(u8);
void BeginTextureRenderTarget(void*);
void EndTextureRenderTarget(void*);
void BlitCanvasToDisplay(void*, int, int);
}

#endif
