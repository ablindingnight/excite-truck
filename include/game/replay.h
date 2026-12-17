#ifndef GAME_REPLAY_H
#define GAME_REPLAY_H
// replay.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"


#ifdef __cplusplus
extern "C++" int IsReplayScreenActive(void);
#endif


#ifdef __cplusplus
void ReplayRun(void);
#endif

#ifdef __cplusplus
int TakeReplayRequest(void);
#endif

#ifdef __cplusplus
int TakeRestartRequest(void);
#endif

#endif
