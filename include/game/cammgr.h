#ifndef GAME_CAMMGR_H
#define GAME_CAMMGR_H
// cammgr.cpp's functions that other files call, as it defines them. Names are guesses.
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

#ifdef __cplusplus
}
#endif

#endif
