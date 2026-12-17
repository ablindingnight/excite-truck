#ifndef GAME_CAMPROJ_H
#define GAME_CAMPROJ_H
// Sets camera projection and prepares track drawing passes.
#include "game/common.h"

extern "C" {
void ResetCameraProjection(void);
void CamProjectionEnd(void);
void InitRaceCameraProjection(s32* event);
void InitWorldRenderBatches(void);
void ReleaseTrackGrafLists(void);
void SetWorldClearColor(void);
void ResetSkyAndFog(void);
void UpdateTrackModels(void);
void DrawSkyAndTrack(const ValMatrix* unused, int arg);
int IsFixedNearFar(void);
void SetupViewProjection(int cam);
}

#endif
