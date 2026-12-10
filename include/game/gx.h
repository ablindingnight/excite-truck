#ifndef GAME_GX_H
#define GAME_GX_H
// gx.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int IsTakingScreenshot(void);
void ResetGxState(void);
void UseGxLightSet(u32 set);
void*AllocDynData(u32 size);
void SetScanlineEffect(u8 on);

#ifdef __cplusplus
}
#endif

#endif
