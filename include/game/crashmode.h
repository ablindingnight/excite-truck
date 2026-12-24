#ifndef GAME_CRASHMODE_H
#define GAME_CRASHMODE_H
// Crash recovery (crashmode.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void InitializeCrashMode(void);
int DrawBoostGauge(int view);
void InitCrashState(int car);
void DrawWhiteout(void);
}

#endif
