#ifndef GAME_KERNEL_H
#define GAME_KERNEL_H
// kernel.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

s32 GetMilliseconds(void);
s64 GetMicroseconds(void);
void BusyWaitMilliseconds(int ms);
void ResetSystem(int mode);

#ifdef __cplusplus
}
#endif

#endif
