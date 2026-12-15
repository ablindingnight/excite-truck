#ifndef GAME_PHYSTASK_H
#define GAME_PHYSTASK_H
// phystask.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void PhobPrintPlayer(s32 pad, const char* fmt, ...);
s32 GetPlayerCarIndex(int i);
void AppendPhysMsg(u8 type, const void* data, u32 n);
s32 GetPhysPlayerCount(void);
s32 GetPhysViewCount(void);
void AppendPhysEvent(u8 type, const void* data, u32 n);
int IsPhysicsFrozen(void);

#ifdef __cplusplus
}
#endif

#endif
