#ifndef GAME_BODY_H
#define GAME_BODY_H

#include "game/common.h"
#include "game/rvec.h"
#include "game/rmtx.h"

// Class and slot names unproven. The object listeners (carlisten.cpp) hand it out.
// A movable obstacle of the track (obstacles.cpp's DynamicObstacle), seen through an all-pure interface.
class Body {
public:
    virtual ValueNode* Desc(void) = 0;         // 0x08: its parameter node
    virtual const char* DynoName(void) = 0;    // 0x0C: the node's "dyno" value
    virtual RVec3* Position(void) = 0;         // 0x10
    virtual RVec3* Velocity(void) = 0;         // 0x14
    virtual s32 GroundHint(void) = 0;          // 0x18
    virtual u8 IsAwake(void) = 0;              // 0x1C: simulating; off after a second without movement
    virtual void SetAwake(int on) = 0;         // 0x20
    virtual void Push(RVec3* velocity, RVec3* at) = 0;                                   // 0x24
    virtual void SetState(const ValMatrix* m, const RVec3& vel, const RVec3& spin) = 0;  // 0x28
    virtual void Respawn(void) = 0;            // 0x2C
};

// Class and slot names unproven. The object listeners (carlisten.cpp) hand it out.
// A fixed object of the track (sphcoll.cpp's StaticCollObject), seen through an all-pure interface.
class SurfBody {
public:
    virtual ValueNode* Desc(void) = 0;         // 0x08: its parameter node (0: built from file data)
    virtual const char* DynoName(void) = 0;    // 0x0C: the node's "dyno" value
    virtual RVec3* Position(void) = 0;         // 0x10
    virtual u8 IsEnabled(void) = 0;            // 0x14
    virtual void SetEnabled(u32 on) = 0;       // 0x18
    virtual void SetSurface(int surface) = 0;  // 0x1C: the shape's surface
    virtual s32 GetSurface(void) = 0;          // 0x20
    virtual u32 GetEventId(void) = 0;          // 0x24
    virtual void SetEventId(u32 id) = 0;       // 0x28
};

#endif
