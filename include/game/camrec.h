#ifndef GAME_CAMREC_H
#define GAME_CAMREC_H
// CamRec holds a view's target, mode, field of view and last two poses.
// The return camera blends the saved pose back towards the truck.

#include "game/common.h"

class CarBody;

// The per-player camera record kept by cammgr (four of them) and copied by namedcam.

// Mount camera timing (plain data; copied word by word).
struct CamMountTime {
    // Never read or written by name (whole camera copies carry it); meaning unknown (four words before start).
    u32 w[4];   // offset 0x0
    f32 start;  // offset 0x10, when the mount last changed
};

// Per-camera flag that a copy-constructed record leaves alone (its copy constructor copies nothing);
// assignment copies it.
struct CamLink {
    // Leaves b alone. Static camera records get their initial zero from static storage.
    CamLink(void) {}
    // Skips b when CalculateCameraPose makes its local copy of the camera record.
    CamLink(const CamLink&) {}
    // Never read: the only use hands the link to UpdateCameraRumble (TV cameras, not reached), which ignores it.
    u8 b;
};

// The camera before the last switch, for blending away from it.
struct CamPrev {
    f32 start;     // offset 0x0, when the switch happened
    // Unread transition snapshot. Reset starts at 90 degrees and placing a tracked car saves its current angle.
    f32 fov;       // offset 0x4
    // Transition saves the pose and reset restores identity. Whole camera copies carry it, but no logic uses it.
    ValMatrix pose;  // offset 0x8
};

// Two small state blocks inside the record (camera shake at 0x160, the pulsing field of view at 0x178). Each is a
// class with a constructor, which changes how a record is copied. Their users take the address and pass it on.
// Camera shake: walks the random shake table (gCamShakeTable), easing between consecutive entries.
struct CamShake {
    // Leaves all six fields for InitCamShake to clear in the CamRec constructor.
    CamShake(void) {}
    s32 idx;   // offset 0x0, current table entry
    s32 acc;   // offset 0x4, time into it
    s32 last;  // offset 0x8, last clock
    f32 t;     // offset 0xC, eased fraction
    // Interpolated shake sample that scales the full direction vector before the separate vertical adjustment.
    f32 x;     // offset 0x10
    // Interpolated shake sample multiplied by the direction's magnitude and added only to the Y component.
    f32 y;     // offset 0x14
};

// "funky_fov": on a camera cut, aim the view angle at a scaled (capped) fov, then ease toward it.
struct FunkyFov {
    // Leaves the clocks, target and eased fraction for InitFunkyFov in the CamRec constructor.
    FunkyFov(void) {}
    // Reset to zero. No US TV camera updates this millisecond timestamp, even while paused.
    s32 last;    // offset 0x0
    // Elapsed milliseconds for the FOV ease. Stays at zero because no US TV camera runs the update.
    s32 acc;     // offset 0x4
    // On a fresh update, stores the scaled FOV capped at gMaxFunkyFov as the first endpoint of the TV camera blend.
    f32 target;  // offset 0x8
    // Reset to 1. No US TV camera uses this easing fraction for camera travel or field of view.
    f32 t;       // offset 0xC
};

// One player's camera record.
struct CamRec {
    CamRec(void);  // inline definition below
    // World view slot used to index gCamRects. InitializeCameraManager assigns every slot up to kWorldViewSlots.
    s32 view_index;             // offset 0x0
    s32 prevMode;       // offset 0x4, the mode last frame
    f32 zoomTime;       // offset 0x8, how long mode 23 has been moving closer
    f32 blendTime;      // offset 0xC, time since the mode changed
    // Active camera mode. Tracking replaces an out-of-range nextMode with 4 before copying it here.
    s32 mode;           // offset 0x10
    // Pending mode. The camera update replaces values outside 0 through 0x21 with 4 before copying it to mode.
    s32 nextMode;       // offset 0x14
    s32 blendFromMode;  // offset 0x18, the mode being blended away from
    // Constant 10 copied to the unread modeA slot. The current camera mode goes to modeB.
    s32 w1C;            // offset 0x1C
    // Car index copied from nextTarget on update. It selects the car record and identifies the sound listener.
    s32 target;         // offset 0x20
    // Requested car index copied to target by tracking and by the named camera return blend.
    s32 nextTarget;     // offset 0x24
    // Eased ground up, used only by cameras never reached (car-pose keeps 95%, in-car TV 90%); (0, 1, 0) on a reset.
    ValVec3 smoothed_up;        // offset 0x28
    // Unused: only camera mode 0 reads it, and nothing selects mode 0. Eased car bounce (keeps 96%); resets zero it.
    ValVec3 smoothed_bounce;        // offset 0x34
    // Starts at zero and receives the car frame position before camera dispatch. No direct reader found.
    ValVec3 eye;        // offset 0x40
    // TV camera target at carFrame.pos with optional shake. UpdateCameraOrientation aims from pose.pos.
    ValVec3 look_at;        // offset 0x4C
    // Camera pose this update, as the mode sets it; the view gets it blended from lastPose (blimp mode: as is).
    ValMatrix pose;       // offset 0x58
    // Pose saved when the physics frame changes. Tracking blends from it except in blimp mode.
    ValMatrix lastPose;   // offset 0x88
    // Physics frame in which the current pose was last saved to lastPose. Repeated updates that frame skip the copy.
    s32 lastFrame;      // offset 0xB8
    // Field of view in radians: 97.5 degrees from each tracking update unless the mode sets its own; the view takes it.
    f32 fov;            // offset 0xBC
    // The target car's draw frame: its mtx moved by offset, taken at each camera update before the mode runs.
    ValMatrix carFrame;   // offset 0xC0
    ValMatrix trailPose;  // offset 0xF0, trails the car (chase cameras)
    // Sound listener velocity: the car's each update; blimp, TV (never runs) and saved pose zero it, overhead its y;
    // chase reads it.
    ValVec3 vel;        // offset 0x120
    // Target car velocity, copied each camera update; chase cameras use its speed and direction (TV shake never runs).
    ValVec3 carVel;     // offset 0x12C
    u8 reset;           // offset 0x138, the camera jumps this frame: no easing
    u8 carReset;        // offset 0x139, reset because the car is new or restarting
    f32 speedFrac;      // offset 0x13C, eased speed, 0 to 1
    // Target car, GetRaceCarRec(target) at each tracking update; 0 before the first. No mode runs without one.
    CarBody* car;       // offset 0x140
    // Car pointer from the last comparison. A change sets both carReset and reset and saves the new pointer.
    CarBody* lastCar;   // offset 0x144
    // Index into the TV camera table. Entering a different region picks one of that region's camera indices at random.
    s32 tvCameraIndex;           // offset 0x148
    // TV camera stores the region here. The change test reads last_region_index instead. Reset writes -1.
    s32 region_index;           // offset 0x14C (-1 = none)
    s32 last_region_index;           // offset 0x150 (-1 = none)
    // Initial camera shake amplitude. Chase shake eases it down over half a second.
    f32 shake_strength;           // offset 0x154
    // Physics time when the shake started. Chase cameras use the elapsed time to ease its strength over half a second.
    f32 shakeStartTime;           // offset 0x158
    // Orbit angle for the X and Z offsets around the car. BumpAngle replaces the initial view index.
    f32 orbitAngle;           // offset 0x15C
    // Per-camera shake samples and timing. Shaky TV cameras use them with car velocity to offset the look-at point.
    CamShake shakeState; // offset 0x160
    // TV zoom state. Reset runs, but no US camera file supplies the TV cameras needed to ease the FOV or position.
    FunkyFov funkyFov;   // offset 0x178
    // Unused TV rumble argument. No US track loads enough TV cameras to call the handler, which ignores this link.
    CamLink link;       // offset 0x188
    f32 eyeLift;        // offset 0x18C, extra eye height while there's no ground under the eye
    // The normal mode 4 camera saves physics time here before the ground check. The clearance adjustment ignores it.
    f32 f190;           // offset 0x190
    // FOV in radians retained for the next camera calculation. Reset uses 67.5 degrees. Some modes replace it
    // immediately.
    f32 lastFov;           // offset 0x194
    f32 headingEase;    // offset 0x198, eased weight for turning the trailing frame
    // Physics chase smooths a signed direction. UpdateChaseCameraView saves the look-back flag as 0 or 1.
    f32 view_direction_state;           // offset 0x19C
    // Starts at -1 for normal tracking. TV focus blur writes a distance of at least 5 before it is copied to the view.
    f32 focus_distance;           // offset 0x1A0
    ValMatrix saved;      // offset 0x1A4, the saved pose (GetCurrentNamedCamPose)
    // Field of view restored with the saved pose. Reset samples the named camera unless physics is frozen.
    f32 saved_fov;           // offset 0x1D4
    // Unused mount timer. The ideal-line blend needs flag 0x100, cleared on physics mode changes after setup.
    CamMountTime mount; // offset 0x1D8
    // Reset sets the hint to -1. Ground projection clears it to zero before querying, even if the query fails.
    s16 camGroundHint;           // offset 0x1EC
    // Saves pose, field of view and physics time on a car reset. The time weights push shake over a quarter second.
    CamPrev prev;       // offset 0x1F0
};

CamShake* InitCamShake(CamShake* p);
void UpdateCamShake(CamShake* s, s32 now, int paused);
void ApplyCamShake(CamShake* s, ValVec3* out, const ValVec3* from, const ValVec3* dir);
FunkyFov* InitFunkyFov(FunkyFov* p);
void UpdateFunkyFov(FunkyFov* f, s32 now, int paused, int fresh, f32 fov);
void CalculateEasedPosition(FunkyFov* f, ValVec3* out, const ValVec3* from, const ValVec3* dir, const ValVec3* to);
void UpdateCameraPose(CamRec* cr, const ValVec3& rotation, f32 fov);
void UpdateCameraRumble(CamLink* link, int paused, ValMatrix* pose, const ValVec3* eye, CarBody* car);

// The free camera (cammgr.cpp): its pose and field of view, also the pose saved while tracking.
extern ValMatrix gFreeCamPose;
extern f32 gCameraFov;

// Initializes a camera record's shake state and defaults.
inline CamRec::CamRec(void) {
    InitCamShake(&shakeState);
    InitFunkyFov(&funkyFov);
}

#endif
