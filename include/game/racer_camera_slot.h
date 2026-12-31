#ifndef GAME_RACER_CAMERA_SLOT_H
#define GAME_RACER_CAMERA_SLOT_H

#include <types.h>
#include "game/math_types.h"
#include "game/common.h"  // ValVec3, ValMatrix (the camera frame: rotation rows + position)

// The camera frame and motion recorded for one racer.
struct CameraRacerSlot {
    // Set while a crash orbit runs for this racer (multiplayer: set, no orbit); camera, awards and HUD test it.
    u8 active;          // offset 0x0
    ValMatrix frame;            // offset 0x4: the camera frame when the orbit started
    // Field of view saved on crash orbit entry. The blend from it to 75 degrees finishes on the first physics frame.
    f32 fov;            // offset 0x34
    // Starting yaw from the frame's forward axis, offset by 135 degrees either way before adding time times spin.
    f32 yaw;            // offset 0x38
    // Seeds pos from carFrame.pos on crash entry. Later stores go unread. Smoothing uses the local raised point.
    ValVec3 target;        // offset 0x3C
    // Smoothed orbit center. The camera starts from this point before moving six units back along its rotated axis.
    ValVec3 pos;           // offset 0x48
    // Orbit centre step per physics frame: 0 at crash entry, then eased 20% toward the gap to 0.7 m up the car's y.
    ValVec3 vel;           // offset 0x54
    // Crash orbit time in seconds. Advances by elapsed physics frames and controls yaw and the blend into the orbit.
    f32 t;              // offset 0x60
    // Orbit yaw rate, rad/s: 13.5 degrees a second against the 135-degree start swing (side from slip or clearance).
    f32 spin;           // offset 0x64
    // Last physics frame sampled. The gap advances orbit time, but only one center step runs per new frame observed.
    s32 frameNo;        // offset 0x68
    CameraRacerSlot(void);
};

#endif
