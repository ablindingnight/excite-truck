#ifndef GAME_WATER_H
#define GAME_WATER_H
// Course water height, reflections and surface drawing. The game reports water even without a surface.
#include "game/common.h"

void InitWater(void);
void FreeWaterSystems(void);
int HasWater(void);
void DrawWater(void);
f32 GetWaterHeight(void);
void ReflectWaterCamera(const ValMatrix* cam, f32 fov);

#endif
