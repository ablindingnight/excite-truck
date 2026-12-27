// FlushRenderQueue in mlist.cpp ends the textured draw when AllocMListDL returns null.
// The other hooks cover batches, world focus, model settings, render targets and canvas output.
// A stripped unit: 10 empty functions (AllocMListDL only returns null) and its statics.
// Called by: gxcanvas, mlist, model, texture, world.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/stub15.h"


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
