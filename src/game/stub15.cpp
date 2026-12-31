// FlushRenderQueue in mlist.cpp ends the textured draw when AllocMListDL returns null.
// The other hooks cover batches, world focus, model settings, render targets and canvas output.
// A stripped unit: 10 empty functions (AllocMListDL only returns null) and its statics.
// Called by: gxcanvas, mlist, model, texture, world.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/stub15.h"


// Unused because track.grf is absent. Would do nothing after the render queue's batch loop.
void FinishMListBatches(void) {}

// Unused. One view needs focus above 0.1, but no TV cameras supply it and the particle test is off.
void OnDrawWorldFocus(void) {}

// Unused without track.grf. Would return null and make the renderer abandon the current batch.
u8* AllocMListDL(s32) { return 0; }

// Unused display list finish hook. No track.grf ships and the allocator could not leave a list open.
void FinishMListDL(s32) {}

// Called even without flat_water. The model wrapper drops the wave period (default 2) before this empty hook.
void drSetWaterWavePeriod(void) {}

// Called even without flat_water. The model wrapper drops the wave amplitude (default 0.025) before this empty hook.
void drSetWaterWaveAmplitude(void) {}

// Ignores the clip flag from model and shadow draws, including the reset to 1 after a texture priority bin.
void SetModelClip(u8) {}

// Ignores the texture; SetRenderToTexture binds it. The env map calls this even on frames that skip its draw.
void BeginTextureRenderTarget(void*) {}

// Ignores the environment map texture passed at the end of mode 2 capture.
void EndTextureRenderTarget(void*) {}

// Unused display blit for the unbuilt CanvasWidget. A destination with flag 4 would receive no pixels.
void BlitCanvasToDisplay(void*, int, int) {}
