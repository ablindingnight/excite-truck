#ifndef GAME_KERNEL_H
#define GAME_KERNEL_H
// kernel.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct KDate {
    u16 year;   // offset 0x0
    u16 month;  // offset 0x2
    u16 day;    // offset 0x4
    u16 hour;   // offset 0x6
    u16 min;    // offset 0x8
    u16 sec;    // offset 0xA
    s32 msec;   // offset 0xC
    s32 wday;   // offset 0x10
};


#ifdef __cplusplus
extern "C" {
#endif

void GetCurrentDate(KDate* date);
s32 GetMilliseconds(void);
s64 GetMicroseconds(void);
void BusyWaitMilliseconds(int ms);
void ResetSystem(int mode);

#ifdef __cplusplus
}
#endif

extern "C" void RegisterResetCallback(int (*callback)(int phase, int mode), const char* name);

#endif
