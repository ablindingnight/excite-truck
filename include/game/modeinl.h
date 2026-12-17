#ifndef GAME_MODEINL_H
#define GAME_MODEINL_H
// modeinl.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/mtx33.h"
#include "game/common.h"

struct GameSound;

#ifdef __cplusplus
extern "C" {
#endif

u32 PackRgba(u8 r, u8 g, u8 b, u8 a);

#ifdef __cplusplus
}
// The inline in ease.h; modeinl.cpp holds the copy the linker kept.
f32 Ease(f32 x);
#endif

struct GameSound;

#ifdef __cplusplus
extern "C" {
#endif

int RoundToNearestInt(f32 x);
void SetScaleMtx33(Mtx33* m, f32 x, f32 y, f32 z);
f32 SquareFloat(f32 x);
void StopGameSound(GameSound* sound);

#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
f32 Dot(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f);
#endif

#endif
