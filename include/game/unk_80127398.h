#ifndef GAME_UNK_80127398_H
#define GAME_UNK_80127398_H
// unk_80127398.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
int IsRaceAbortRequested(void);
void ClearRaceAbortRequest(void);
void KeepSystemAlive(void);
void UpdateSystemNow(void);
void ExitWithCallbacks(s32 exit_code);
}

#endif
