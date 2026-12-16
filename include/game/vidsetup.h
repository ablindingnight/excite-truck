#ifndef GAME_VIDSETUP_H
#define GAME_VIDSETUP_H
// vidsetup.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int SetFogEnabled(int on);
void FinishVideoFrame(void);
void StoreAndSetFogRange(f32 r, f32 g, f32 b);

#ifdef __cplusplus
}
#endif

#endif
