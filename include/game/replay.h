#ifndef GAME_REPLAY_H
#define GAME_REPLAY_H
// replay.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

void ReplayRun(void);
extern "C++" int IsReplayScreenActive(void);
int TakeRestartRequest(void);
int TakeReplayRequest(void);

#endif
