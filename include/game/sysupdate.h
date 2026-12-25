#ifndef GAME_SYSUPDATE_H
#define GAME_SYSUPDATE_H
// sysupdate.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

int IsRaceAbortRequested(void);
void ClearRaceAbortRequest(void);
void KeepSystemAlive(void);
void UpdateSystemNow(void);
void ExitWithCallbacks(s32 exit_code);

#endif
