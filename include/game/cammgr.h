#ifndef GAME_CAMMGR_H
#define GAME_CAMMGR_H
// The camera functions that other files call. Most are in cammgr.cpp; GetBlimpCamMode, SetBlimpCamFlags,
// GetBlimpCamFlags and SetFlyCamGate are in blimpcam.cpp.
#include "game/cscript.h"
#include "game/common.h"

typedef int (*CamGate)(s32 x, s32 y);

class CarBody;
struct CamView;

s32 GetBlimpCamMode(void);
void SetBlimpCamFlags(u32 hi);
u32 GetBlimpCamFlags(void);
CamGate SetFlyCamGate(CamGate value);
void UpdateRumbleFixedTvCamera(CamRec* c, const ValVec3& w, const ValVec3* eye, f32 fov);
void InitializeCameraManager(int nViews);
void ResetCameraManager(void);
void CleanupCameraManager(void);
ValMatrix* GetCameraPose(int i);
CamRec* GetCameraRec(int i);
void SetCameraShake(CarBody* car, f32 strength);
// A camera's mode (CamRec::mode): what UpdateCameraMode does with it each frame. 4 to 6, 8, 0x17, 0x1B and 0x1D are
// chase cameras that follow on from the previous mode, and 0xF the fourth car camera; they stay numbers so far.
// Who sets which: cammgr.cpp top. Nothing sets 3, 8, 9, 0xF, 0x12 to 0x14, 0x16, 0x18, 0x1A to 0x1E or 0x21, and only
// code that never runs sets 0x17. 5 is also the label the crash orbit writes after posing the camera itself
// (racerslot.cpp); the chase case 5 runs only from debug key F5.
enum CamMode {
    kCamCarPose = 0,             // CalculateCameraPoseFromCar
    kCamCarMounted = 1,          // UpdateCarMountedCamera
    kCamFrame = 2,               // UpdateCameraFrame
    kCamFrameFromCar = 3,        // UpdateCameraFrameFromCar
    kCamDown = 7,                // a chase camera; replay's "down" (Replay:CAMERA_DOWN)
    kCamChaseView = 9,           // UpdateChaseCameraView
    kCamOverhead = 0xA,          // UpdateOverheadCamera
    kCamTv = 0xB,                // UpdateTvCameraMode
    kCamLeft = 0xC,              // car camera 1, replay's "left" (Replay:CAMERA_LEFT)
    kCamRight = 0xD,             // car camera 2, replay's "right"
    kCamUp = 0xE,                // car camera 3, replay's "up"
    kCamOverhead2 = 0x10,        // UpdateOverheadCamera too
    kCamBlimp = 0x11,            // UpdateBlimpCamera
    kCamFree = 0x12,             // ApplyFreeCamPose
    kCamFixed = 0x13,            // gFixedCameraFrame
    kCamTrackside = 0x14,        // gTracksideCamFrame
    kCamSavedPose = 0x15,        // RestoreSavedCameraPose; its callers re-save the pose every frame
    kCamChaseFromPrevious = 0x16,  // UpdateChaseCameraFromPreviousMode
    kCamIdealLine = 0x18,        // UpdateIdealLineCamera (car-mounted unless physics flag bit 8)
    kCamAnimation = 0x19,        // InterpolateCameraAnimation
    kCamOrbit8 = 0x1A,           // orbits the car at 8 m
    kCamOrbit9 = 0x1C,           // orbits the car at 9 m
    kCamFarOrbit = 0x1E,         // orbits from 20 m out
    kCamNamedBlend = 0x20,       // CalculateNamedCameraBlend
    kCamNamed = 0x21             // UpdateNamedCameraView
};
void SetCameraNextMode(s32 mode, int view_index, u8 cycle_request);  // mode: a CamMode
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
void UpdateCamMode(CamRec* c, u8* useCamGround, int idx);
f32 GetCamZoomTimer(int i);
void SetCameraFarPlane(f32 farPlane);
void UpdateCameraTracking(CamView* view, int idx);

extern u8 gTvCamInCar;

#endif
