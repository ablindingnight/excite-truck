#ifndef GAME_GTIME_H
#define GAME_GTIME_H
// gtime.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

f32 GetElapsedSeconds(void);

void PauseGameTime(void);
void ResetGTime(void);
void ResumeGameTime(void);
void UpdateGlobalTime(void);

#ifdef __cplusplus
}
#endif

#endif
