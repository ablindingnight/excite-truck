#ifndef GAME_LOADTIMER_H
#define GAME_LOADTIMER_H
// loadtimer.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

void LoadTimerBegin(const char* name, int, int, f32 duration);
void LoadTimerProgress(void);


#ifdef __cplusplus
void DrawFade2(f32 alpha);
#endif

#ifdef __cplusplus
void LoadTimerEnd(const char* name);
#endif

#ifdef __cplusplus
void LoadTimerInit(void);
#endif

#ifdef __cplusplus
void LoadTimerMark(const char* name, f32 step);
#endif

#ifdef __cplusplus
void LoadTimerShutdown(void);
#endif

#endif
