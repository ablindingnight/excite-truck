// A stripped unit: 10 empty functions and its statics. Called by: gxcanvas, model, texture.
#include "game/common.h"
#include "game/moduletag.h"


extern "C" {

void fn_802DB2A0(void) {}

void fn_802DB2A4(void) {}

u8* AllocMListDL(s32) { return 0; }

void fn_802DB2B0(s32) {}

void drSetWaterWavePeriod(void) {}

void drSetWaterWaveAmplitude(void) {}

void SetModelClip(u8) {}

void BeginTextureRenderTarget(void*) {}

void EndTextureRenderTarget(void*) {}

void BlitCanvasToDisplay(void*, int, int) {}

}  // extern "C"
