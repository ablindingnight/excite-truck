#ifndef GAME_SHADOWVOL_H
#define GAME_SHADOWVOL_H
// Collects shadow casters and draws their shadow volumes.
#include "game/common.h"

struct RaceSetup;
class AnimObj;

extern "C" {
void InitShadowVolumes(RaceSetup* setup);
void FreeShadowVolumes(void);
void DrawShadowVolumePass(int unused);
void UpdateShadowVolumes(void);
void ResetShadowVolumes(void);
void RegisterShadowCaster(AnimObj* caster);
void AddStaticShadow(const char* model, const ValMatrix* mtx, u32 color, f32 alpha, f32 radius);
void SetShadowColor(u32 color);
}

#endif
