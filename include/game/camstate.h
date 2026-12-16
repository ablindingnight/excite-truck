// Camera poses and per-frame camera state.
#ifndef GAME_CAMSTATE_H
#define GAME_CAMSTATE_H

#include "game/common.h"
#include "game/plainvec.h"

struct CamRec;

#ifdef __cplusplus
extern "C" {
#endif
void CalculateCameraPoseFromCar(CamRec* c);
void UpdateCameraFrame(CamRec* cr);
void UpdateCarMountedCamera(CamRec* p);
void UpdateCameraFrameFromCar(CamRec* cr);
void UpdateOverheadCamera(int unused, CamRec* cr);
void UpdateCameraOrientation(CamRec* cr, f32 fov, f32 dist, f32 zoom, f32 stiff);
void AdjustCameraForGround(CamRec* c, const CVec3* move);
void UpdateTvZoomCamera(CamRec* p);
void UpdateTvCloseupCamera(CamRec* cr);
void AdjustCameraPosition(CamRec* cr, f32 k, f32 dist);
void SetupFixedCameraPose(CamRec* cr);
void SetupWheelCameraPose(CamRec* cr);
void SetupReverseWheelCameraPose(CamRec* cr);
void SetupButtCameraPose(CamRec* cr);
void OrbitCameraAroundCar(CamRec* cr, f32 radius, f32 height, f32 speed);
void CalculateCameraPoseFromCarFrame(CamRec* cr);
void RestoreSavedCameraPose(CamRec* cr);
void UpdateNamedCameraView(CamRec* p);
void UpdateChaseCameraFromPreviousMode(CamRec* p);
#ifdef __cplusplus
}
#endif

#endif
