#ifndef GAME_SUNFLARE_H
#define GAME_SUNFLARE_H
// sunflare.cpp's functions that other files use, as it defines them.
#include "game/common.h"

void InitializeSunFlare(void);
void FreeSunFlare(void);
void HideSunFlares(void);
void DrawSunAndFlares(void);
void SetSunFlareDirection(const ValVec3* dir);
// SetSunColor and SetSunFlareIntensity are called only by trackmod's graf handlers, which never run in the
// retail game, so the sun sprite keeps InitializeSunSprite's white (0xFFFFFFFF).
void SetSunColor(u32 rgb);
void SetSunFlareIntensity(f32 intensity);

#endif
