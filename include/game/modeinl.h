#ifndef GAME_MODEINL_H
#define GAME_MODEINL_H
// modeinl.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/mtx33.h"
#include "game/common.h"

struct GameSound;

void StopGameSound(GameSound* sound);
u32 PackRgba(u8 r, u8 g, u8 b, u8 a);
int RoundToNearestInt(f32 x);
// C name: panelvol.cpp keeps its own C copy of this function.
extern "C" f32 SquareFloat(f32 x);
void SetScaleMtx33(Mtx33* m, f32 x, f32 y, f32 z);

f32 Dot(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f);
// The inline in ease.h; modeinl.cpp holds the copy the linker kept.
f32 Ease(f32 x);

#endif
