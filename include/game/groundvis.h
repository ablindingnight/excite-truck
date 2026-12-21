#ifndef GAME_GROUNDVIS_H
#define GAME_GROUNDVIS_H

#include "game/common.h"

struct UMat;

// groundvis.cpp's functions, as it defines them.

extern "C" {
void InitGroundVis(void);
void ShutdownGroundVis(void);
void PrepareGroundSceneResources(void);
void LoadGroundTrees(void);
void BuildVisibleGround(const ValMatrix* cam);
void BuildGroundForCurrentView(void);
void DrawUIGround(void);
void DrawGround(void);
void DrawGroundPlacers(void);
void DrawWorldTrees(void);
void SetCurrentGroundSet(UMat* g);
int IsPositionOffRoad(const ValVec3* p);
// groundvis.cpp: whether a point is over water.
int IsOverWater(const ValVec3& p);
void DrawGroundSky(void);
s32 GetWaterLayer(void);
int HasSwlmap(void);
int IsCrystalMode(void);
int GetGroundSurfaceType(const ValVec3* p);
}

#endif
