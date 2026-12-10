#ifndef GAME_RECORDMGR_H
#define GAME_RECORDMGR_H
// recordmgr.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void LockRaceResults(void);
void UnlockRaceResults(void);

#ifdef __cplusplus
}
#endif

#endif
