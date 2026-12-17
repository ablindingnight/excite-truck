#ifndef GAME_GRAF_H
#define GAME_GRAF_H
// Loads track scenery and draws changing outdoor backgrounds.
#include "game/common.h"

extern "C" {
int LoadGrafResource(const char* name);
void UnloadGrafResource(void);
void PrepareTrackRenderResources(void);
void ClearGrafLists(void);
void UpdateModelHandlers(void);
void ReflectWaterForView(int view);
void PrepareGroundForView(void);
void DrawTrackGraf(void);
void SetGrafCullDistanceBias(f32 distance_bias);
void DrawSkyAndLightning(void);
f32 GetSkyParallaxScale(void);
void LoadTrackTrees(void);
}

#endif
