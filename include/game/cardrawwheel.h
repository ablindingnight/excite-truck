#ifndef GAME_CARDRAWWHEEL_H
#define GAME_CARDRAWWHEEL_H

#include "game/common.h"

// One wheel in the car's draw state (0x6C bytes): CarDrawState::wheels, also
// carmodel's per-wheel state and wheelmod's (it reads up to flags at 0x60).
struct CarDrawWheel {
    ValVec3 pos;     // offset 0x0: interpolated mount point
    // Wheel ground point copied into the draw state. Wheel effects use it as their world position.
    ValVec3 ground;  // offset 0xC
    // Wheel normal copied directly into the draw state. The effects update copies all three components from here.
    ValVec3 normal;  // offset 0x18
    // Draw state takes current suspension travel without the wheel position blend. This copy goes unread.
    f32 suspensionTravel; // offset 0x24
    // Wheel yaw copied into the draw pose. Wheels 1 and 3 add a half turn to face the opposite side.
    f32 steer;      // offset 0x28
    // Z rotation applied to the car frame's axes before wheel steering and the right-side half turn.
    f32 camber_angle;        // offset 0x2C
    // Copied to wheel effects. The wheel model sets bit 0x10 only for speeds above 30 in the positive direction.
    f32 angular_speed;       // offset 0x30
    // Wheel spin angle for drawing, backed up from the current angle by the unused fraction of the physics tick.
    f32 angle;               // offset 0x34
    // Compression sent to effects. Ground contact subtracts 1.4 and floors at zero. Airborne wheels send zero.
    f32 comp;       // offset 0x38
    // The contact force projected onto the car's right axis is copied here but goes unread in the draw state.
    f32 force_right;    // offset 0x3C
    // Carries the contact force along the car's forward axis. Wheel drawing does not use this copy.
    f32 force_forward;  // offset 0x40
    // The source wheel resets this value to zero. Nothing updates it before the unused copy to the draw state.
    f32 v10;        // offset 0x44
    // All six entries are set to zero when the wheel draw state is filled. No direct reader found.
    f32 f48[6];     // offset 0x48
    // Wheel state bits. In PoseFromState, 8 keeps the previous pose and returns. Otherwise 2 takes priority over 4.
    s32 flags;      // offset 0x60
    // Becomes the effects wheel's contact flag. All four contacts together set bit 0x02 in the effects car flags.
    u8 grounded;    // offset 0x64
    u8 pad65[3];
    // Last ground surface type passed to effects. It can persist in the air, so contact is sent separately.
    s32 groundH;    // offset 0x68
};

#endif
