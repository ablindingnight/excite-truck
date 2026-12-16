#ifndef GAME_PHYSTASK_H
#define GAME_PHYSTASK_H
// phystask.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern f32 gPhysicsTickAlpha;  // render interpolation factor between the last two physics steps (1 = current frame)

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

extern "C" void SetChalListOpenRequest(u8 requested);

#endif
