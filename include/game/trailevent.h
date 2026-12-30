#ifndef GAME_TRAILEVENT_H
#define GAME_TRAILEVENT_H
// Physics sends records for effects and object visibility. The trail handler
// selects a system by surface. It calls Impact when force exceeds 200
// and Touch otherwise.

#include "game/common.h"
#include "game/ptrint.h"

// The physics messages that more than one file knows: the sender fills one and the handler registered for its number
// reads it.

// Message 0: a car scrapes along the world. collisionsound sends it, sparks makes sparks of it.
struct SurfaceMessage {
    RVec3 velocity;  // offset 0x0
    // Contact point for sparks. Each emission pair shares a random offset of up to 0.15 along each axis.
    RVec3 position;  // offset 0xC
    s16 material;    // offset 0x18
    s32 car;         // offset 0x1C: -1 when it is no car
};

// Message 1: a car hits something. collisionsound sends it, sparks makes sparks and debris of it.
struct CollisionMessage {
    RVec3 velocity;  // offset 0x0
    // Impact point used to spawn debris and sparks. The second car's message keeps the same position.
    RVec3 position;  // offset 0xC
    // Impact impulse after any owner swap. A second car gets the same impulse. The effects code tests its magnitude.
    RVec3 impulse;   // offset 0x18
    RVec3 normal;    // offset 0x24: the contact's normal
    // Car index used for the effect hint and debris. A second car gets its own message with the velocity reversed.
    s32 car;         // offset 0x30
    s32 kind;        // offset 0x34: the surface
    // Leaves the impact fields unset until collision response fills the message for the first car.
    CollisionMessage() {}
};

// Message 4: a car's exhaust bangs. carbody sends it, fire draws the flame.
struct BackfireEvt {
    s32 car;        // offset 0x0
    f32 x;          // offset 0x4
    f32 engineRpm;  // offset 0x8
    s32 mode;       // offset 0xC
    int Car(void) const { return car; }
};

// Message 5, emitted by collision response and read by terrain trails.
struct TrailEvent {
    // Contact point for dust and mud. Each uses the event velocity and emits only when its accumulator is full.
    ValVec3 pos;     // offset 0x0
    // First contact velocity. DustTrail::Impact halves X/Z and uses 0.5 * abs(Y) for spread. Touch passes all of vel.
    RVec3 vel;     // offset 0xC
    RVec3 dir;     // offset 0x18
    f32 force;    // offset 0x24
    s32 who;      // offset 0x28
    // Second surface index. For terrain trails in slots 0 to 7, force above 200 calls Impact, else Touch.
    s32 surface;  // offset 0x2C
};

// Message 7: a car's window breaks. cardmg sends it, sparks throws the shards.
struct GlassMsg {
    RVec3 pos;  // offset 0x0
    RVec3 vel;  // offset 0xC
    s16 car;    // offset 0x18
};

// Message 9: an obstacle's torch is lit or put out. obstacles sends it, fire keeps the flame.
struct TorchFire {
    ValVec3 pos;  // offset 0x0
    UPtrInt key;  // offset 0xC: the obstacle's address, to tell the torches apart
    u8 on;        // offset 0x10
};

// Message 12: a static object is switched on or off. sphcoll sends it, trackobj shows or hides the object.
struct ObjMsg {
    s32 id;      // offset 0x0
    u8 visible;  // offset 0x4
};

#endif
