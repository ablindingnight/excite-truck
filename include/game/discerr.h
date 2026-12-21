#ifndef GAME_DISCERR_H
#define GAME_DISCERR_H
// discerr.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void drIdle(void);
int IsDiscErrorActive(void);
int IsResetRequested(void);
void SetupSystemCallbacks(void);
void ClearPostRetraceCallback(void);
}

extern volatile u8 gGxFrameInProgress;

#endif
