#ifndef GAME_MODEINL_H
#define GAME_MODEINL_H
// modeinl.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

u32 PackRgba(u8 r, u8 g, u8 b, u8 a);
f32 LerpFloat(f32 a, f32 b, f32 t);

#ifdef __cplusplus
}
// The inline in ease.h; modeinl.cpp holds the copy the linker kept.
f32 Ease(f32 x);
#endif

#endif
