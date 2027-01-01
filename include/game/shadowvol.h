#ifndef GAME_SHADOWVOL_H
#define GAME_SHADOWVOL_H
// The ground pass asks registered truck and wheel models for shadows in each view.
#include "game/common.h"

struct RaceSetup;
class AnimObj;

void InitShadowVolumes(RaceSetup* setup);
void FreeShadowVolumes(void);
void DrawShadowVolumePass(int unused);
void UpdateShadowVolumes(void);
void ResetShadowVolumes(void);
void RegisterShadowCaster(AnimObj* caster);
void AddStaticShadow(const char* model, const ValMatrix* mtx, u32 groupMask, f32 extendDist, f32 cutoffDist);
// Called only by trackmod's ShadowColorTMH (graf-only, never run in the retail game); the colour stays
// InitShadowVolumes' 0x50000000.
void SetShadowColor(u32 color);

#endif
