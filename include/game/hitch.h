#ifndef GAME_HITCH_H
#define GAME_HITCH_H

#include "game/common.h"
#include "game/rvec.h"

class RigidBody;

// Spring joint between a point on its owner body and another body (or a fixed world point). Only the trailer uses it
// (trailer.cpp); obstacles.cpp defines the functions below.
struct Hitch {
    // Clears both body pointers, stretch and load for the trailer hitch. None of the four event types adds trailers.
    Hitch(void) {
        owner = 0;
        other = 0;
        stretch = 0.0f;
        load = 0.0f;
    }
    RVec3 at;           // offset 0x0: the point on `other` (its local frame), or the world point
    RigidBody* other;  // offset 0xC: the other body (0 for a fixed world point)
    RVec3 local;        // offset 0x10: the point on `owner`, in its local frame
    f32 k;              // offset 0x1C: spring constant
    f32 damp;           // offset 0x20: damping
    // Unused: no shipped event makes trailers. Extension limit; the spring stops at it, overload counts only past it.
    f32 limit;          // offset 0x24
    f32 stretch;        // offset 0x28: rest length
    // Unused: no shipped event makes trailers. Length minus rest length; the trailer compares it with limit.
    f32 load;           // offset 0x2C
    // Stores the XZ distance between hitch points. Stretch uses the full 3D length and never reads this field.
    f32 horizontal_length;            // offset 0x30
    // The trailer would transform the hitch point and take force there. None of the four event types adds trailers.
    RigidBody* owner;  // offset 0x34
};

void AttachHitchToBody(Hitch* hitch, const RVec3* at, RigidBody* body, f32 k, f32 limit);
void AttachHitch(Hitch* hitch, const RVec3* at, RigidBody* car, const RVec3* carAt, f32 k, f32 limit);
void ApplyJointSpringDamping(Hitch* hitch);

#endif
