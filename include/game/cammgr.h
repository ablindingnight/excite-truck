#ifndef GAME_CAMMGR_H
#define GAME_CAMMGR_H
// cammgr.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/cscript.h"
#include "game/common.h"

typedef int (*CamGate)(s32 x, s32 y);

extern u8 gTvCamInCar;

struct CamRec;

#ifdef __cplusplus
class CarBody;
extern "C" {
void SetCameraShake(CarBody* car, f32 strength);
#endif

CamGate SetFlyCamGate(CamGate gate);
s32 GetBlimpCamMode(void);
void SetBlimpCamFlags(u32 flags);
u32 GetBlimpCamFlags(void);
u32 GetCameraTarget(int i);
void SetCameraNextMode(s32 mode, int view_index, u8 cycle_request);
void SetCameraNextTarget(s32 target, int view_index);

CamRec* GetCameraRec(int i);
s32 GetCameraMode(int i);
void ResetCameraManager(void);
int GetCamPlayerCount(void);
void SetSavedCameraPose(const ValMatrix* pose, int view_index, f32 fov);
ValMatrix* GetCameraPose(int i);
void GetCameraPoseAndFov(int view_index, ValMatrix* out, f32* fov);
void GetCamPose(int idx, int type, ValMatrix* pose, f32* fov);
f32 GetCamZoomTimer(int i);

void CleanupCameraManager(void);
void InitializeCameraManager(int nViews);
int IsCrashCameraActive(void);
void QueueNextCameraTarget(int i);
void QueuePrevCameraTarget(int i);
void SetCameraFarPlane(f32 farPlane);
void StartCameraTransition(CarBody* car);
s32 TakePendingCameraOffset(int i);
void UpdateCamMode(CamRec* c, u8* own, int idx);

#ifdef __cplusplus
}
#endif




#ifdef __cplusplus
extern "C" {
#endif
void UpdateTracksideCamera(CamRec* c, const f32* w, const f32* eye, f32 fov);
#ifdef __cplusplus
}
#endif

#endif
