#ifndef GAME_CAMMGR_H
#define GAME_CAMMGR_H
// cammgr.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

u32 GetCameraTarget(int i);
void SetCameraNextMode(s32 a, int i, u8 b);
void SetCameraNextTarget(s32 a, int i);

#ifdef __cplusplus
}
#endif

#endif
