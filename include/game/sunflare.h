#ifndef GAME_SUNFLARE_H
#define GAME_SUNFLARE_H
// sunflare.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void InitializeSunFlare(void);
void FreeSunFlare(void);
void HideSunFlares(void);
void DrawSunAndFlares(void);
void SetSunFlareDirection(const ValVec3* dir);
void SetSunColor(u32 rgb);
void SetSunFlareIntensity(f32 intensity);
}

#endif
