#ifndef GAME_GTIME_H
#define GAME_GTIME_H
// Menu animation time in seconds, with pauses between regular windows and during HOME.
#include "game/common.h"

f32 GetElapsedSeconds(void);
void ResetGTime(void);
void PauseGameTime(void);
void ResumeGameTime(void);
void UpdateGlobalTime(void);

#endif
