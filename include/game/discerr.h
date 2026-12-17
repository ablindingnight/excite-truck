#ifndef GAME_DISCERR_H
#define GAME_DISCERR_H
// discerr.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int IsDiscErrorActive(void);

#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void ClearPostRetraceCallback(void);
int IsResetRequested(void);
void SetupSystemCallbacks(void);
void drIdle(void);
#ifdef __cplusplus
}
#endif

#endif
