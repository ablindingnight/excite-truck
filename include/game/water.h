#ifndef GAME_WATER_H
#define GAME_WATER_H
// water.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

f32 GetWaterHeight(void);
int HasWater(void);

void DrawWater(void);
void FreeWaterSystems(void);
void InitWater(void);
void ReflectWaterCamera(const ValMatrix* cam, f32 fov);

#ifdef __cplusplus
}
#endif

#endif
