#ifndef GAME_SUNFLARE_H
#define GAME_SUNFLARE_H
// Effects setup owns the sprites, sky updates their visibility and world draws them in a single view.
#include "game/common.h"

void InitializeSunFlare(void);
void FreeSunFlare(void);
void HideSunFlares(void);
void DrawSunAndFlares(void);
void SetSunFlareDirection(const ValVec3* dir);
// Unused: the track model handlers that would adjust colour and intensity need track.grf.
void SetSunColor(u32 rgb);
void SetSunFlareIntensity(f32 intensity);

#endif
