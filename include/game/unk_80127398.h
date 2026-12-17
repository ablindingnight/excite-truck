#ifndef GAME_UNK_80127398_H
#define GAME_UNK_80127398_H
// unk_80127398.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void KeepSystemAlive(void);

int IsRaceAbortRequested(void);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void ClearRaceAbortRequest(void);
void UpdateSystemNow(void);
void ExitWithCallbacks(s32 exit_code);
#ifdef __cplusplus
}
#endif

#endif
