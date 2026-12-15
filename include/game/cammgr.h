#ifndef GAME_CAMMGR_H
#define GAME_CAMMGR_H
// cammgr.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

u32 GetCameraTarget(int i);
void SetCameraNextMode(s32 mode, int view_index, u8 cycle_request);
void SetCameraNextTarget(s32 target, int view_index);

#ifdef __cplusplus
}
#endif

#endif
