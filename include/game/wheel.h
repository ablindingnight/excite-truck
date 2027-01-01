#ifndef GAME_WHEEL_H
#define GAME_WHEEL_H

#include "game/common.h"
#include "game/rigid.h"

// A wheel knocked off a truck (wheel.cpp). CreateWheelPhob makes the rigid body under the tag "WheelPhob".
// SetActive controls the shape. With it off, PostUpdate still checks age, but only a live wheel steps its body.
class Wheel : public RigidBody {
public:
    Wheel(void);
    virtual void Init(BodyDesc* bd);
    virtual ~Wheel(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual void PostUpdate(void);
    virtual void FillDrawState(u8* buf);
    virtual s32 GetPacketSize(const RPacket* packet);
    virtual void ApplyPackets(const RPacket* a, const RPacket* b, f32 t, s32* na, s32* nb);
    virtual s32 FillPacket(RPacket* packet);
    void InitLoose(const ValMatrix* pose, const RVec3* linear_velocity, const RVec3* angular_velocity, const s16* hint);
    // Spawn time. PostUpdate activates the wheel at ages from 0.3 to under 40 seconds only while Y exceeds -499.5.
    f32 time;   // offset 0x1EC
    // Source car slot saved when a loose wheel is reused. A live wheel pose uses it to find the car's wheel model.
    s32 car;    // offset 0x1F0
    // Wheel number on the source car. Selects the detached wheel's radius at spawn and its model for a live pose.
    s32 index;  // offset 0x1F4
    // PostUpdate requires age above 0 and below 40 seconds and Y above -499.5. Activation also waits for age 0.3.
    u8 live;    // offset 0x1F8
};

void ResetLooseWheels(void);
void ClearLooseWheels(void);
void SpawnLooseWheel(int car, int index, const ValMatrix* pose, const RVec3* linear_velocity,
                     const RVec3* angular_velocity);

#endif
