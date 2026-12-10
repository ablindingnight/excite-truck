#ifndef GAME_EFXMAN_H
#define GAME_EFXMAN_H
// efxman.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

f32 EfxRandomFloat(f32 lo, f32 hi);
s32 GetEfxCarCount(void);
u32 EfxRandomMod(u32 n);

#ifdef __cplusplus
}
#endif

#endif
