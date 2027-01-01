#ifndef GAME_SYSUPDATE_H
#define GAME_SYSUPDATE_H
// HOME waits, background updates, the race abort check and the stop on a failed resource load.
#include "game/common.h"

int IsRaceAbortRequested(void);
void ClearRaceAbortRequest(void);
void KeepSystemAlive(void);
void UpdateSystemNow(void);
void ExitWithCallbacks(s32 exit_code);

#endif
