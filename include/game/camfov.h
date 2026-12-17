#ifndef GAME_CAMFOV_H
#define GAME_CAMFOV_H
// Updates chase camera height pitch and viewing angle.
#include "game/common.h"

struct CamRec;

extern "C" {
void ResetCameraHeightParameters(void);
void ResetCameraHeightTracking(void);
void UpdateChaseCameraForMode(int to, int from, CamRec* cam);
void UpdateChaseCameraUsingPreviousMode(int to, CamRec* cam);
f32 GetCameraPitchOffset(int mode, f32 t);
void UpdateChaseCameraView(CamRec* c);
}

#endif
