#ifndef GAME_GTIME_H
#define GAME_GTIME_H
// gtime.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
f32 GetElapsedSeconds(void);
void ResetGTime(void);
void PauseGameTime(void);
void ResumeGameTime(void);
void UpdateGlobalTime(void);
}

#endif
