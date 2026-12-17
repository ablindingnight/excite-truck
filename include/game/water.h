#ifndef GAME_WATER_H
#define GAME_WATER_H
// water.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void InitWater(void);
void FreeWaterSystems(void);
int HasWater(void);
void DrawWater(void);
f32 GetWaterHeight(void);
void ReflectWaterCamera(const ValMatrix* cam, f32 fov);
}

#endif
