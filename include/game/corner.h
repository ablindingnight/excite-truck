#ifndef GAME_CORNER_H
#define GAME_CORNER_H

#include "game/rvec.h"

class RigidBody;

// A contact corner: a body-space point on a rigid body that pushes back from the ground (pooled by corners.cpp,
// linked via RigidBody::contacts at 0xD0; used by rigid, carbody, and obstacles).
struct Corner {
    // Starts an unlinked corner at rest at the origin with spring 1000, friction -1000 and no damping.
    Corner(void) {
        pos.x = 0.0f;
        pos.y = 0.0f;
        pos.z = 0.0f;
        spring = 1000.0f;
        friction = -1000.0f;
        damping = 0.0f;
        vel.x = 0.0f;
        vel.y = 0.0f;
        vel.z = 0.0f;
        next = 0;
    }
    void Hit(RigidBody* body);
    void Stop(void);

    Corner* next;  // offset 0x0: the body's list (RigidBody::contacts)
    // Body-local contact point. Both ground and polygon tests rotate it and add the owning body's position.
    RVec3 pos;     // offset 0x4
    // Ground stiffness times penetration gives the normal load. Separating or stationary corners use one fifth.
    f32 spring;    // offset 0x10
    // Caps tangential force at half the normal load, or twice it on obstacle corners. The cap is at least 4.45.
    f32 friction;  // offset 0x14
    // Always zero on added corners. The alternate spring force that subtracts normal speed times damping is unused.
    f32 damping;   // offset 0x18
    // Not a speed: the tangent velocity x frame time summed in contact, capped at 0.02; friction adds -30 x mass x it.
    RVec3 vel;     // offset 0x1C
};

#endif
