#ifndef GAME_LOADTIMER_H
#define GAME_LOADTIMER_H
// loadtimer.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

void LoadTimerInit(void);
void LoadTimerBegin(const char* name, int, int, f32 duration);
void LoadTimerMark(const char* name, f32 step);
void LoadTimerProgress(void);
void LoadTimerEnd(const char* name, int);
void DrawFade2(f32 alpha);
void LoadTimerShutdown(void);

#endif
