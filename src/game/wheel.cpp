// Loose wheels in Excite Race, Challenge, Versus and Tutorial. Each race sets up five, with room for 16.
// When the body point nearest a wheel first dents more than eight inches, a single random roll can knock
// that wheel off. Defeating an opponent in Crush knocks off all four. Loose wheels inherit the truck's
// orientation and rotation, plus their own axle spin. They take the truck's velocity just above the contact
// point. The game reuses the next sphere even if still rolling, copies the wheel radius and enables collision at once.
// Each step ends by showing the original wheel model only while the wheel is above -499.5 m and its age is
// over zero and under 40 seconds. From that check on, collision also requires at least 0.3 seconds of age.
// Motion slows and torque acts as the wheel spins. A failed ground check or angular speed at or below
// 0.01 rad/s parks it at -500 m. Reset parks all five and starts over with the first.
// Unused: three routines would measure, record and play back wheel motion. Body recording does nothing,
// packet playback stays off and replays rerun physics.
// Talks to: world, cardmg, crushmaster, rigid, collvol, ground, phystask, wheelmod.
#include "game/ground.h"
#include "game/mem.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/common.h"

#include "game/moduletag.h"

#include "game/wheel.h"
#include "game/animslot.h"
#include "game/carbody.h"
#include <revolution/MTX/vec.h>
#include "game/collshape.h"
#include "game/rvec.h"
#include "game/vec3_inl.h"
#include "game/rmtx.h"
#include "game/collvol.h"
#include "game/rigid.h"
#include "game/shapes.h"
#include "game/mathutil.h"
#include "game/units.h"

// A loose wheel's description.
struct WheelDesc : RigidDesc {
    // Sphere radius in inches, 18; SpawnLooseWheel sets the car wheel's radius and Reset sets 1.
    f32 radius;  // offset 0x18
    // Sphere stiffness in lbf per inch, 500, times stiffK squared.
    f32 stiff;   // offset 0x1C
    // Stiffness scale, 0.6; its square multiplies stiff.
    f32 stiffK;  // offset 0x20
    // The sphere's skin, 0.8.
    f32 skin;    // offset 0x24
};


s32 gLooseWheelCount;  // wheels in the pool
s32 gNextLooseWheel;  // next wheel to throw
Wheel* gLooseWheels[16];

// Resets both the loose wheel count and the index of the next loose wheel.
void ResetLooseWheels(void) {
    gLooseWheelCount = 0;
    gNextLooseWheel = 0;
}

// Sets the loose wheel count to 0; ShutdownCarBodyModule calls it.
void ClearLooseWheels(void) { gLooseWheelCount = 0; }

// DetachWheelFromCar reuses the next loose wheel if the pool has any.
// It takes the supplied motion and the original wheel's radius.
void SpawnLooseWheel(int car, int index, const ValMatrix* pose, const RVec3* linear_velocity,
                     const RVec3* angular_velocity) {
    if (gLooseWheelCount >= 1) {
        Wheel* w = gLooseWheels[gNextLooseWheel];
        CarBody* c = GetRaceCarRec(car);
        w->InitLoose(pose, linear_velocity, angular_velocity, &c->hint[0]);
        f32 now = gPhysicsTime;
        w->car = car;
        w->index = index;
        w->time = now;
        w->SetActive(1);
        SphereShape* sphere = (SphereShape*)w->Shape();
        f32 radiusv = c->wheels[index].radius;
        sphere->radius = radiusv;
        if (++gNextLooseWheel >= gLooseWheelCount) {
            gNextLooseWheel = 0;
        }
    }
}

// Starts a loose wheel with car and wheel indices zero and a zero time stamp.
Wheel::Wheel(void) {
    index = 0;
    car = 0;
    time = 0.0f;
}

// Does nothing; destructor of the loose wheel physics object that CreateWheelPhob makes.
Wheel::~Wheel(void) {}

// Prepare a loose wheel as a rigid body 200 meters below the world origin. Give it a collision sphere
// with the supplied friction. Convert the radius from inches to meters and the stiffness from pounds-force
// per inch to newtons per meter, then multiply the stiffness by the square of the wheel's stiffness scale.
// Enable ground contact, set the release time to zero and add the wheel to the list of spare loose wheels.
// When a wheel comes off a truck, the game records the actual release time and uses that wheel's radius.
void Wheel::Init(BodyDesc* bd) {
    WheelDesc* d = (WheelDesc*)bd;
    SphereShape* sphere;
    RigidBody::Init(bd);
    f32 kk = d->stiffK;
    f32 r = In(d->radius);
    f32 k = Lbf(d->stiff) / kInch;
    f32 stiff = k * (Sq(kk));
    RVec3 c(0.0f, 0.0f, 0.0f);
    f32 skin = d->skin;
    mtx.pos = RVec3(0.0f, -200.0f, 0.0f);
    CollVolume::Transform();
    sphere = new ("wheel-volume") SphereShape(this, &mtx, stiff, skin, r, c);
    AddShape(sphere);
    uses_ground_collision = 1;
    time = 0.0f;
    gLooseWheels[gLooseWheelCount++] = this;
}


// After the rigid body draw state, stores the car, wheel index, spin about the wheel's X axis and live flag.
void Wheel::FillDrawState(u8* buf) {
    RigidBody::FillDrawState(buf);
    WheelPose* p = (WheelPose*)(buf + draw_state_offset);
    p->car = car;
    p->index = index;
    p->spin = PSVECDotProduct(&avel, &mtx.rot.x);
    p->live = live;
}

// After the collision update a wheel is active above y = -499.5
// from age 0.3 seconds up to but excluding 40 seconds.
void Wheel::PostUpdate(void) {
    CollVolume::PostUpdate();
    f32 now = gPhysicsTime;
    live = now > time && now < time + 40.0f;
    if (mtx.pos.y <= -499.5f) {
        live = 0;
    }
    SetActive(live && now >= time + 0.3f);
}

// Runs RigidBody::Reset, sets time and live to 0, parks the wheel at y -500, resets its shape (sphere radius 1.0f),
// sets gNextLooseWheel to 0 and leaves the wheel inactive.
void Wheel::Reset(void) {
    RigidBody::Reset();
    time = 0.0f;
    live = 0;
    mtx.pos = RVec3(0.0f, -500.0f, 0.0f);
    CollVolume::Transform();
    SetActive(1);
    CollShape* shape = Shape();
    if (shape) {
        shape->Reset();  // slot 0x28 (wakes the shape)
        ((SphereShape*)shape)->radius = 1.0f;
    }
    gNextLooseWheel = 0;
    SetActive(0);
}

// While live: steps the rigid body, keeps y at or above -500 and slightly damps vel and avel. A spinning wheel
// (|avel| > 0.01) gets a torque from the tilt of its axle (rot.x) and a y torque from its speed along the axle; unless
// it spins and SnapToGroundWithHint succeeds, it is parked at y -500. A wheel that is not live clears nImp.
void Wheel::Update(void) {
    if (live) {
        RigidBody::Update();
        if (mtx.pos.y < -500.0f) {
            mtx.pos.y = -500.0f;
        }
        ScaleVector(&avel, avel, 1.0f - 0.002f * kFrameTime);
        ScaleVector(&vel, vel, 1.0f - 0.02f * kFrameTime);
        f32 spin = PSVECMag(&avel);
        int park = 1;
        if (spin > 0.01f) {
            f32 lean = mtx.rot.x.y;
            RVec3 t;
            CalculateVectorCrossProduct(&t, mtx.rot.x, RVec3(0.0f, 1.0f, 0.0f));
            lean = Ft(Lbf(10.0f)) * lean;
            f32 len = PSVECMag(&t);
            f32 k = lean / ((1.0f > len) ? 1.0f : len);
            ScaleVector(&t, t, k);
            AddTorque(t);
            AddTorque(RVec3(0.0f, 100.0f * (PSVECDotProduct(&mtx.rot.x, &vel) / spin), 0.0f));
            RVec3 pos = mtx.pos;
            if (SnapToGroundWithHint(hint, &pos)) {
                park = 0;
            }
        }
        if (park) {
            mtx.pos.y = -500.0f;
        }
    } else {
        nImp = 0;
    }
}

// Transforms the collision volume at the new pose, then copies both velocities and the car's first hint.
void Wheel::InitLoose(const ValMatrix* pose, const RVec3* linear_velocity, const RVec3* angular_velocity,
                      const s16* hint) {
    mtx = *pose;
    CollVolume::Transform();
    vel = *linear_velocity;
    avel = *angular_velocity;
    SetHint(*hint);
}

// Unused: (see top) returns 33 bytes for a nonzero live byte and 1 byte for zero.
s32 Wheel::GetPacketSize(const RPacket* packet) {
    s32 n = 1;
    if (*(u8*)packet) {
        n = 0x21;
    }
    return n;
}

// Unused: (see top) writes the live byte and appends the 32-byte rigid body packet only when live.
s32 Wheel::FillPacket(RPacket* packet) {
    u8* b = (u8*)packet;
    b[0] = live;
    if (live) {
        return RigidBody::FillPacket((RPacket*)(b + 1)) + 1;
    }
    return 1;
}

// Unused: (see top) sets both sizes. Two live packets make a live wheel and blend the rigid body data by t.
// Otherwise clears live and linear velocity and sets y to -500.5.
void Wheel::ApplyPackets(const RPacket* a, const RPacket* b, f32 t, s32* na, s32* nb) {
    *na = GetPacketSize(a);
    *nb = GetPacketSize(b);
    const u8* pa = (const u8*)a;  // a wheel's packet is its live byte, then the body's packet if it is live
    const u8* pb = (const u8*)b;
    if (pa[0] && pb[0]) {
        s32 sa;
        s32 sb;
        live = 1;
        RigidBody::ApplyPackets((const RPacket*)(pa + 1), (const RPacket*)(pb + 1), t, &sa, &sb);
    } else {
        live = 0;
        mtx.pos.y = -500.5f;
        vel.x = 0.0f;
        vel.y = 0.0f;
        vel.z = 0.0f;
    }
}
