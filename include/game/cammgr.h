#ifndef GAME_CAMMGR_H
#define GAME_CAMMGR_H
// cammgr.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/cscript.h"
#include "game/common.h"

typedef int (*CamGate)(s32 x, s32 y);

class CarBody;
struct CamView;

extern "C" {
s32 GetBlimpCamMode(void);
void SetBlimpCamFlags(u32 hi);
u32 GetBlimpCamFlags(void);
CamGate SetFlyCamGate(CamGate value);
}
void UpdateTracksideCamera(CamRec* c, const ValVec3& w, const ValVec3* eye, f32 fov);
void InitializeCameraManager(int nViews);
void ResetCameraManager(void);
void CleanupCameraManager(void);
ValMatrix* GetCameraPose(int i);
CamRec* GetCameraRec(int i);
void SetCameraShake(CarBody* car, f32 strength);
void SetCameraNextMode(s32 mode, int view_index, u8 cycle_request);
void SetCameraNextTarget(s32 target, int view_index);
s32 TakePendingCameraOffset(int i);
void QueuePrevCameraTarget(int i);
void QueueNextCameraTarget(int i);
int GetCamPlayerCount(void);
void SetSavedCameraPose(const ValMatrix* pose, int view_index, f32 fov);
u32 GetCameraTarget(int i);
s32 GetCameraMode(int i);
int IsCrashCameraActive(void);
void StartCameraTransition(CarBody* car);
void GetCamPose(int idx, int type, ValMatrix* pose, f32* fov);
void GetCameraPoseAndFov(int view_index, ValMatrix* out, f32* fov);
void UpdateCamMode(CamRec* c, u8* own, int idx);
f32 GetCamZoomTimer(int i);
void SetCameraFarPlane(f32 farPlane);
void UpdateCameraTracking(CamView* view, int idx);

extern u8 gTvCamInCar;

#endif
