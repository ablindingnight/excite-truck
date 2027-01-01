#ifndef GAME_LOADTIMER_H
#define GAME_LOADTIMER_H
// Loading measurements and the fade over the race picture on replay exit.
#include "game/common.h"

void LoadTimerInit(void);
void LoadTimerBegin(const char* name, int, int, f32 duration);
void LoadTimerMark(const char* name, f32 step);
void LoadTimerProgress(void);
void LoadTimerEnd(const char* name, int);
void DrawFade2(f32 alpha);
void LoadTimerShutdown(void);

#endif
