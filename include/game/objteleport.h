#ifndef GAME_OBJTELEPORT_H
#define GAME_OBJTELEPORT_H

#include "game/common.h"

// A teleport target (ringchal): the pose a car is put at (placecar's PlaceCarAtTeleport reads mtx.pos and the
// forward axis mtx.rot.z), whether it is set, and its radius.
struct ObjTeleport {
    // Clears the triggered and valid flags and sets the teleport radius to 80.
    ObjTeleport(void) {
        triggered = 0;
        valid = 0;
        radius = 80.0f;
    }
    // Does no per-target cleanup when the ring challenge discards its teleport array.
    ~ObjTeleport(void) {}
    // Teleport frame. Ground placement uses its horizontal heading, while ring respawn scales the full Z axis.
    ValMatrix mtx;  // offset 0x0
    // Set on the new current teleport and cleared on the old one. Respawn at the next teleport requires this flag.
    bool triggered;         // offset 0x30
    // Set unconditionally after loading the transform and radius, so the next test never rejects a teleport.
    u8 valid;       // offset 0x31
    u8 pad32[2];
    // Defaults to 80. At exactly this distance the car is neither outside the radius nor close enough to advance.
    f32 radius;     // offset 0x34
};

#endif
