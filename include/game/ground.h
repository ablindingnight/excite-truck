#ifndef GAME_GROUND_H
#define GAME_GROUND_H
// ground.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void ResetGroundHint(s16* hint);
f32 GetGroundHeightNoHint(f32 x, f32 z);
void GetGroundHeightAt(f32 x, f32 z, f32* y, int fixed);
f32 GetGroundHeightKeepHint(const s16* hint, f32 x, f32 z);
f32 GetGroundHeightWithHint(s16* hint, f32 x, f32 z);

#ifdef __cplusplus
}
#endif

#endif
