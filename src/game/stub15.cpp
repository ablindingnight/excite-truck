// Runs but does nothing: these steps ignore requests to clip models, adjust waves and draw into textures.
// The game selects the texture separately.
// Unused: the remaining steps would draw no focus effect, track batches or canvas on the screen.
// Talks to: model, texture, world, mlist, gxcanvas.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/stub15.h"


// Unused: no track.grf ships. This would do nothing after the last drawing batch.
void FinishMListBatches(void) {}

// Unused: the focus effect would need one view and a focus distance above 0.1. No TV camera supplies
// that distance and the particle test is off. Even if called, this step would draw nothing.
void OnDrawWorldFocus(void) {}

// Unused: no track.grf ships. This would provide no space for drawing commands, so the renderer would
// end the textured draw and skip the rest of the current batch.
u8* AllocMListDL(s32) { return 0; }

// Unused: even with track.grf, the failed allocation would leave no display list to finish.
void FinishMListDL(s32) {}

// Runs but does nothing: the game discards the wave period before this step, even the default of 2.
void drSetWaterWavePeriod(void) {}

// Runs but does nothing: the game discards the wave amplitude before this step, even the default of 0.025.
void drSetWaterWaveAmplitude(void) {}

// Runs but does nothing: ignores clipping requests for models and shadows, including the request to
// reset clipping after a group of textures with the same priority.
void SetModelClip(u8) {}

// Runs but does nothing: ignores the texture. The reflection map makes this call even on updates that reuse
// the last drawing. A separate call selects the texture for drawing.
void BeginTextureRenderTarget(void*) {}

// Runs but does nothing: the race view passes the reflection texture here even when the map was not redrawn.
void EndTextureRenderTarget(void*) {}

// Unused: the game never creates the canvas window. Copying its canvas to the screen would draw no pixels.
void BlitCanvasToDisplay(void*, int, int) {}
