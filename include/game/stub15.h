#ifndef GAME_STUB15_H
#define GAME_STUB15_H
// These drawing steps leave the picture unchanged. The unused request for drawing space would always fail.
#include "game/common.h"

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

#endif
