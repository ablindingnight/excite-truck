#ifndef GAME_LOADTIMER_H
#define GAME_LOADTIMER_H
// loadtimer.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

void LoadTimerBegin(const char* name, int, int, f32 duration);
void LoadTimerProgress(void);

#endif
