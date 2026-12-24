// A stripped unit: 10 empty functions and its statics. Called by: gxcanvas, model, texture.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/stub15.h"


extern "C" {

void FinishMListBatches(void) {}

void OnDrawWorldFocus(void) {}

u8* AllocMListDL(s32) { return 0; }

void FinishMListDL(s32) {}

void drSetWaterWavePeriod(void) {}

void drSetWaterWaveAmplitude(void) {}

void SetModelClip(u8) {}

void BeginTextureRenderTarget(void*) {}

void EndTextureRenderTarget(void*) {}

void BlitCanvasToDisplay(void*, int, int) {}

}  // extern "C"
