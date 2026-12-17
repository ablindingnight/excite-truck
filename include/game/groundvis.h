#ifndef GAME_GROUNDVIS_H
#define GAME_GROUNDVIS_H

#include "game/common.h"

#ifdef __cplusplus
struct UMat;
#endif

// groundvis.cpp: whether a point is over water.
extern "C" int IsOverWater(const ValVec3& p);

// groundvis.cpp's functions, as it defines them.
#ifdef __cplusplus
extern "C" {
#endif

int HasSwlmap(void);


void ShutdownGroundVis(void);
s32 GetWaterLayer(void);
void InitGroundVis(void);
void PrepareGroundSceneResources(void);
void SetCurrentGroundSet(UMat* g);
void BuildGroundForCurrentView(void);
void BuildVisibleGround(const ValMatrix* cam);
void DrawGround(void);
int IsPositionOffRoad(const ValVec3* p);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void DrawGroundPlacers(void);
void DrawGroundSky(void);
void DrawUIGround(void);
void DrawWorldTrees(void);
int IsCrystalMode(void);
void LoadGroundTrees(void);
#ifdef __cplusplus
}
#endif

#endif
