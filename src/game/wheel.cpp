// Loose wheels (0x801AFC28-0x801B06C8): up to 16 rigid spheres ("wheel-volume") that a crashing car throws
// off. Each spawn takes the next wheel of the pool, places it at the car wheel's pose and velocity and gives it
// that wheel's radius; a wheel is live for 40 seconds (it collides after the first 0.3), keeps rolling upright
// with a small torque, and is parked below the world (y -500) when idle or off the ground. Also packs its
// pose into the render buffer and its state into replay packets. Names are guesses apart from the string.
// Talks to: rigid, sphcoll, collvol, phystask, ground, cardmg.
#include "game/lerpmtx.h"
#include "game/common.h"

#include "game/moduletag.h"

#include "game/wheel.h"
#include "game/carbody.h"
#include <revolution/MTX/vec.h>
#include "game/collshape.h"
#include "game/rvec.h"
#include "game/rmtx.h"
#include "game/collvol.h"
#include "game/rigid.h"
#include "game/shapes.h"
#include "game/mathutil.h"
#include "game/units.h"

extern "C" {
int SnapToGroundWithHint(s16* h, const void* pos);  // still on the ground
}

void* operator new(size_t size, const char* tag);

extern f32 gPhysicsTime;    // time
extern f32 gPhysicsTickAlpha;    // tick alpha
extern f32 __float_epsilon[];  // FLT_EPSILON

struct RPacket;
struct BodyDesc;
class CollVolume;


struct WheelDesc {
    u8 pad0[0x18];
    f32 radius;  // offset 0x18
    f32 stiff;   // offset 0x1C
    f32 stiffK;  // offset 0x20
    f32 skin;    // offset 0x24
};

// The wheel's render state, written at its offset in the frame buffer.
struct WheelPose {
    ValMatrix mtx;   // offset 0x0
    s16 hint;   // offset 0x30
    s32 car;    // offset 0x34
    s32 index;  // offset 0x38
    f32 spin;   // offset 0x3C
    u8 live;    // offset 0x40
};

extern "C" CarBody* GetRaceCarRec(int car);

s32 gLooseWheelCount;  // wheels in the pool
s32 gNextLooseWheel;  // next wheel to throw
Wheel* gLooseWheels[16];

extern "C" void InitLooseWheel(Wheel* wheel, const ValMatrix* pose, const RVec3* linear_velocity, const RVec3* angular_velocity, const s16* hint);

extern "C" {

void ResetLooseWheels(void) {
    gLooseWheelCount = 0;
    gNextLooseWheel = 0;
}

void ClearLooseWheels(void) { gLooseWheelCount = 0; }

void SpawnLooseWheel(int car, int index, const ValMatrix* pose, const RVec3* linear_velocity, const RVec3* angular_velocity) {
    if (gLooseWheelCount >= 1) {
        Wheel* w = gLooseWheels[gNextLooseWheel];
        CarBody* c = GetRaceCarRec(car);
        InitLooseWheel(w, pose, linear_velocity, angular_velocity, &c->hint[0]);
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

}  // extern "C"

Wheel::Wheel(void) {
    index = 0;
    car = 0;
    time = 0.0f;
}

Wheel::~Wheel(void) {}

void Wheel::Init(BodyDesc* bd) {
    WheelDesc* d = (WheelDesc*)bd;
    SphereShape* sphere;
    RigidBody::Init(bd);
    f32 kk = d->stiffK;
    f32 r = In(d->radius);
    f32 k = Lbf(d->stiff) / 0.0254f;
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


static inline void LerpV(RVec3* d, const RVec3* a, const RVec3* b, f32 t) {
    f32 x = Lerp(a->x, b->x, t);
    f32 y = Lerp(a->y, b->y, t);
    f32 z = Lerp(a->z, b->z, t);
    d->x = x;
    d->y = y;
    d->z = z;
}

static inline RVec3 LerpV(const RVec3& a, const RVec3& b, f32 t) {
    return RVec3(Lerp(a.x, b.x, t), Lerp(a.y, b.y, t), Lerp(a.z, b.z, t));
}


void Wheel::FillDrawState(u8* buf) {
    WheelPose* p = (WheelPose*)(buf + draw_state_offset);
    InterpolateDrawPose(p->mtx, prev, world, gPhysicsTickAlpha);
    p->hint = hint[0];
    p = (WheelPose*)(buf + draw_state_offset);
    p->car = car;
    p->index = index;
    p->spin = PSVECDotProduct(&avel, &mtx.rot.x);
    p->live = live;
}

void Wheel::PostUpdate(void) {
    CollVolume::PostUpdate();
    f32 now = gPhysicsTime;
    live = now > time && now < time + 40.0f;
    if (mtx.pos.y <= -499.5f) {
        live = 0;
    }
    SetActive(live && now >= time + 0.3f);
}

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

/* Helper name unproven. */
static inline RVec3 Cross(const ValVec3& a, const ValVec3& b) {
    RVec3 r;
    PSVECCrossProduct(&a, &b, &r);
    return r;
}

void Wheel::Update(void) {
    if (live) {
        RigidBody::Update();
        if (mtx.pos.y < -500.0f) {
            mtx.pos.y = -500.0f;
        }
        avel.x *= 1.0f - 0.002f * 0.016683351f;
        avel.y *= 1.0f - 0.002f * 0.016683351f;
        avel.z *= 1.0f - 0.002f * 0.016683351f;
        vel.x *= 1.0f - 0.02f * 0.016683351f;
        vel.y *= 1.0f - 0.02f * 0.016683351f;
        vel.z *= 1.0f - 0.02f * 0.016683351f;
        f32 spin = PSVECMag(&avel);
        int park = 1;
        if (spin > 0.01f) {
            f32 lean = mtx.rot.x.y;
            RVec3 t = Cross(mtx.rot.x, RVec3(0.0f, 1.0f, 0.0f));
            lean = Ft(Lbf(10.0f)) * lean;
            f32 len = PSVECMag(&t);
            f32 k = lean / ((1.0f > len) ? 1.0f : len);
            t.x *= k;
            t.y *= k;
            t.z *= k;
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

extern "C" void InitLooseWheel(Wheel* wheel, const ValMatrix* pose, const RVec3* linear_velocity, const RVec3* angular_velocity, const s16* hint) {
    wheel->mtx = *pose;
    wheel->CollVolume::Transform();
    wheel->vel = *linear_velocity;
    wheel->avel = *angular_velocity;
    wheel->hint[0] = *hint;
}

s32 Wheel::GetPacketSize(const RPacket* packet) {
    s32 n = 1;
    if (*(u8*)packet) {
        n = 0x21;
    }
    return n;
}

s32 Wheel::FillPacket(RPacket* packet) {
    u8* b = (u8*)packet;
    b[0] = live;
    if (live) {
        return RigidBody::FillPacket((RPacket*)(b + 1)) + 1;
    }
    return 1;
}

void Wheel::ApplyPackets(f32 t, const RPacket* a, const RPacket* b, s32* na, s32* nb) {
    *na = GetPacketSize(a);
    *nb = GetPacketSize(b);
    if (*(const u8*)a && *(const u8*)b) {
        s32 sa;
        s32 sb;
        live = 1;
        RigidBody::ApplyPackets(t, (const RPacket*)((const u8*)a + 1), (const RPacket*)((const u8*)b + 1), &sa, &sb);
    } else {
        live = 0;
        mtx.pos.y = -500.5f;
        vel.x = 0.0f;
        vel.y = 0.0f;
        vel.z = 0.0f;
    }
}
