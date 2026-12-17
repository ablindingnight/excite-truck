#ifndef GAME_CAMREC_H
#define GAME_CAMREC_H

#include "game/common.h"

class CarBody;

// The per-player camera record kept by cammgr (four of them) and copied by namedcam.

typedef ValVec3 CamVec3;

// Mount camera timing (plain data; copied word by word).
struct CamMountTime {
    u32 w[4];   // offset 0x0
    f32 start;  // offset 0x10, when the mount last changed
};

// Per-camera flag that a copy-constructed record leaves alone (its copy constructor copies nothing);
// assignment copies it.
struct CamLink {
    CamLink(void) {}
    CamLink(const CamLink&) {}
    u8 b;
};

// The camera before the last switch, for blending away from it.
struct CamPrev {
    f32 start;     // offset 0x0, when the switch happened
    f32 fov;       // offset 0x4
    ValMatrix pose;  // offset 0x8
};

// Two small state blocks inside the record (camera shake at 0x160, the pulsing field of view at 0x178). Each is a
// class WITH a constructor: retail's copy-construction of a record (cammgr CalculateCameraPose) moves their float members
// with lfs/stfs, while assigning a record (namedcam) moves each block as one run of words. The copy-shape harness
// (FACTS 2026-11-17) shows only a constructor class member does both; plain u32 arrays copied as words in both.
// Their users take the address and pass it on. Names unproven.
// Camera shake: walks the random shake table (gCamShakeTable), easing between consecutive entries.
struct CamShake {
    CamShake(void) {}
    s32 idx;   // offset 0x0, current table entry
    s32 acc;   // offset 0x4, time into it
    s32 last;  // offset 0x8, last clock
    f32 t;     // offset 0xC, eased fraction
    f32 x;     // offset 0x10
    f32 y;     // offset 0x14
};

// "funky_fov": on a camera cut, aim the view angle at a scaled (capped) fov, then ease toward it.
struct FunkyFov {
    FunkyFov(void) {}
    s32 last;    // offset 0x0
    s32 acc;     // offset 0x4
    f32 target;  // offset 0x8
    f32 t;       // offset 0xC
};

// One player's camera record.
struct CamRec {
    CamRec(void);  // fn_8026A600 (inline definition below)
    s32 view_index;             // offset 0x0
    s32 prevMode;       // offset 0x4, the mode last frame
    f32 zoomTime;       // offset 0x8, how long mode 23 has been moving closer
    f32 blendTime;      // offset 0xC, time since the mode changed
    s32 mode;           // offset 0x10
    s32 nextMode;       // offset 0x14
    s32 blendFromMode;  // offset 0x18, the mode being blended away from
    s32 w1C;            // offset 0x1C
    s32 target;         // offset 0x20
    s32 nextTarget;     // offset 0x24
    CamVec3 smoothed_up;        // offset 0x28
    CamVec3 smoothed_bounce;        // offset 0x34
    CamVec3 eye;        // offset 0x40
    CamVec3 look_at;        // offset 0x4C
    ValMatrix pose;       // offset 0x58
    ValMatrix lastPose;   // offset 0x88
    s32 lastFrame;      // offset 0xB8
    f32 fov;            // offset 0xBC
    ValMatrix carFrame;   // offset 0xC0
    ValMatrix trailPose;  // offset 0xF0, trails the car (chase cameras)
    CamVec3 vel;        // offset 0x120
    CamVec3 carVel;     // offset 0x12C
    u8 reset;           // offset 0x138, the camera jumps this frame: no easing
    u8 carReset;        // offset 0x139, reset because the car is new or restarting
    f32 speedFrac;      // offset 0x13C, eased speed, 0 to 1
    CarBody* car;       // offset 0x140
    CarBody* lastCar;   // offset 0x144
    s32 tvCameraIndex;           // offset 0x148
    s32 region_index;           // offset 0x14C (-1 = none)
    s32 last_region_index;           // offset 0x150 (-1 = none)
    f32 shake_strength;           // offset 0x154
    f32 shakeStartTime;           // offset 0x158
    f32 orbitAngle;           // offset 0x15C
    CamShake shakeState; // offset 0x160
    FunkyFov funkyFov;   // offset 0x178
    CamLink link;       // offset 0x188
    f32 eyeLift;        // offset 0x18C, extra eye height while there's no ground under the eye
    f32 f190;           // offset 0x190
    f32 lastFov;           // offset 0x194
    f32 headingEase;    // offset 0x198, eased weight for turning the trailing frame
    f32 view_direction_state;           // offset 0x19C
    f32 focus_distance;           // offset 0x1A0
    ValMatrix saved;      // offset 0x1A4, the saved pose (GetCurrentNamedCamPose)
    f32 saved_fov;           // offset 0x1D4
    CamMountTime mount; // offset 0x1D8
    s16 camGroundHint;           // offset 0x1EC
    CamPrev prev;       // offset 0x1F0
};

extern "C" {
CamShake* InitCamShake(CamShake* p);
void UpdateCamShake(CamShake* s, s32 now, int paused);
void ApplyCamShake(CamShake* s, ValVec3* out, const ValVec3* from, const ValVec3* dir);
FunkyFov* InitFunkyFov(FunkyFov* p);
void UpdateFunkyFov(FunkyFov* f, s32 now, int paused, int fresh, f32 fov);
void CalculateEasedPosition(FunkyFov* f, ValVec3* out, const ValVec3* from, const ValVec3* dir, const ValVec3* to);
void UpdateCameraPose(CamRec* cr, const ValVec3& rotation, f32 t);
void UpdateCameraRumble(CamLink* link, int paused, ValMatrix* pose, const ValVec3* eye, CarBody* car);
}

// The free camera (cammgr.cpp): its pose and field of view, also the pose saved while tracking.
extern ValMatrix gFreeCamPose;
extern f32 gCameraFov;

// PROVISIONAL: original shared constructor definition ownership.
// Inline emission puts the retained constructor after the generated unit initializer.
inline CamRec::CamRec(void) {
    InitCamShake(&shakeState);
    InitFunkyFov(&funkyFov);
}

#endif
