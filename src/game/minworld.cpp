// Minimal world (0x802526E0-0x80253258): a tiny rigid-body sandbox where trucks are dropped on a
// ring of radius 325 around the origin and kept circling at a set speed. The slot table mirrors each
// body for the caller. Names are guesses apart from the timeout message.
#include "game/v2.h"
#include <string.h>
#include "game/common.h"
#include "game/rvec4.h"
#include "game/random.h"
#include "game/heightfld.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/floatval.h"
#include "game/sqrtf.h"
#include "game/rvec.h"
#include "game/minworld.h"
#include "game/carsetup.h"
#include "game/masslist.h"

#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include "game/mvec4.h"
#include <math.h>
#include "game/vec3_inl.h"
#include "game/v2ops.h"
#include "game/nearzero.h"

// Ring radius (name unproven). A whole number, so it is loaded, not folded.
const f32 kMWRingRadius = 325;

struct MWSpeed {
    s32 f0;
    f32 speed;  // offset 0x4
};

#define NearZero(x) (FAbs(x) <= __float_epsilon[0])

s32 gMinWorldBodyCount;      // body count
MWSpeed gMinWorldTargetSpeed;  // target speed
u8 gMinWorldReleased;
f32 gMinWorldStepTime;  // step accumulator
u8 gMinWorldTimeoutWarned;
MinWorldSlot gMinWorldSlots[2];

static inline void Perp(V2* v) {
    f32 t = v->x;
    v->x = -v->y;
    v->y = t;
}

extern "C" {

// A frame at a random angle on the ring (radius 325), 4 above the ground there.
void GetRandomRingFrame(ValMatrix* ring_frame) {
    f32 a = GetRandomFloatInRange(0, 0.0f, 6.2831855f);
    V2 d;
    d.x = 1.0f;
    d.y = 0.0f;
    Rotate2D(&d, a);
    FromGround(&ring_frame->pos, &d);
    ScaleVector(&ring_frame->pos, ring_frame->pos, kMWRingRadius);
    ring_frame->pos.y = 4.0f + GetHeightfieldHeight(0, ring_frame->pos.x, ring_frame->pos.z);
    FromGround(&ring_frame->rot.x, &d);
    Perp(&d);
    FromGround(&ring_frame->rot.z, &d);
    PSVECCrossProduct(&ring_frame->rot.z, &ring_frame->rot.x, &ring_frame->rot.y);
}

// Puts the body back on the ring in x and z and sets its horizontal velocity to speed around the ring. Sets its spin
// about y from its z axis against the radial direction; when more than 1.5 above the ground it also adds
// axisX * u^3 + axisZ * v^3 (u is the ground normal's dot with its z axis, v minus its dot with its x axis) and damps
// the spin by 0.98.
void KeepBodyOnRing(MassSet* body, f32 speed) {
    RVec3 p(body->pos.x, body->pos.y, body->pos.z);
    ValVec3 velocity;
    RVec3 a;
    // The whole orientation is read, although this response uses only X and Z.
    RVec3 axisZ, axisY, axisX;
    ValVec3 n;
    V2C d;
    d.SetXZ(p);
    V2 e;
    f32 len;
    if (Len2(d.x, d.y) < 1.0f) {
        d.x = 1.0f;
        d.y = 0.0f;
    }
    len = sqrt(Len2(d.x, d.y));
    if (!NearZero(len)) {
        f32 k = kMWRingRadius / len;
        ScaleVector2f(&d, &d, k);
    }
    p.x = d.x;
    p.z = d.y;
    body->pos = p;
    e = d;
    {
        f32 k = 1.0f / SqrtF(Len2(e.x, e.y));
        ScaleVector2f(&e, &e, k);
    }
    V2 t = e;
    Perp(&t);
    len = SqrtF(Len2(t.x, t.y));
    if (!NearZero(len)) {
        f32 k = speed / len;
        ScaleVector2f(&t, &t, k);
    }
    {
        velocity.y = body->vel.y;
        velocity.x = t.x;
        velocity.z = t.y;
        body->vel = velocity;
        a.Set(body->angular_velocity.x, body->angular_velocity.y, body->angular_velocity.z);
        f32 h;
        f32 depth;
        { // Snapshot the colliding body's orientation axes before applying impact response.
            axisZ.Set(body->rot[2].x, body->rot[2].y, body->rot[2].z);
            axisY.Set(body->rot[1].x, body->rot[1].y, body->rot[1].z);
            axisX.Set(body->rot[0].x, body->rot[0].y, body->rot[0].z);
        }
        V2C zz(axisZ.x, axisZ.z);
        a.y = -2.5f * AddScaledF(zz.x * e.x, e.y, zz.y);
        h = GetHeightfieldHeight(&n, p.x, p.z);
        depth = p.y - h;
        depth = MaxF(0.0f, depth);
        if (depth > 1.5f) {
            f32 u = PSVECDotProduct(&n, &axisZ);
            f32 v = -PSVECDotProduct(&n, &axisX);
            f32 u3 = Mul(u * u, u);
            f32 v3 = Mul(v * v, v);
            // Two complete scaled-vector additions; keep each lane X then Z.
            AddScaledVec3(&a, a, axisX, u3);
            AddScaledVec3(&a, a, axisZ, v3);
            ScaleVector(&a, a, 0.98f);
        }
        body->angular_velocity = a;
    }
}

void ResetMinWorldCar(int i) {
    ValMatrix m;
    GetRandomRingFrame(&m);
    ResetMassListCar(i, &m, 30.0f);
}

void ShutdownMinWorld(void) {
    FreeMassList();
    gMinWorldBodyCount = 0;
}

// Adds a body with the default car setup and drops it on the ring.
void CreateMinWorldCar(void) {
    int i = gMinWorldBodyCount++;
    AddMassListCar();
    {
        CarSetup c;
        InitCarPhysicsParams(&c);
        ApplyCarSetupToPhysics(i, &c);
    }
    memset(&gMinWorldSlots[i], 0, sizeof(MinWorldSlot));
    ResetMinWorldCar(i);
    gMinWorldSlots[i].valid = 1;
}

void ReleaseMinWorld(void) {
    gMinWorldReleased = 1;
    gMinWorldBodyCount--;
}

// Keeps every body on the ring, runs PostUpdateAllCars, then copies each body's frame, velocities, wheel angles (0 to
// 2 pi) and wheel heights into its slot.
void UpdateMinWorldSlots(void) {
    ContactSet* w;
    MassSet* bodies;
    ContactSet* wheels;
    const MVec4* c;
    int i;
    CrossSet* cross;
    CxEntry* cx;
    MassSet* b;
    MinWorldSlot* s;
    s32 n;
    GetMassListArrays(&bodies, &wheels, &cross, &cx, &n);
    for (i = 0; i < n; i++) {
        KeepBodyOnRing(&bodies[i], gMinWorldTargetSpeed.speed);
    }
    PostUpdateAllCars();
    for (i = 0; i < n; i++) {
        s = &gMinWorldSlots[i];
        b = &bodies[i];
        w = &wheels[i];
        c = cross[i].wheel_anchors;
        int j;
        s->frame.pos.Set(b->pos.x, b->pos.y, b->pos.z);
        s->frame.rot.x.Set(b->rot[0].x, b->rot[0].y, b->rot[0].z);
        s->frame.rot.y.Set(b->rot[1].x, b->rot[1].y, b->rot[1].z);
        s->frame.rot.z.Set(b->rot[2].x, b->rot[2].y, b->rot[2].z);
        s->vel.Set(b->vel.x, b->vel.y, b->vel.z);
        s->avel.Set(b->angular_velocity.x, b->angular_velocity.y, b->angular_velocity.z);
        GVec4 drop(w->suspension_travel);
        s->spin = w->wheel_angles;
        for (j = 0; j < 4; j++) {
            s->spin[j] = fmod(6.2831855f + s->spin[j], 6.2831855f);
            RVec3 p(c[j].x, c[j].y, c[j].z);
            s->wheelY[j] = drop[j] + p.y;
        }
        w->wheel_angles = MVec4(s->spin.x, s->spin.y, s->spin.z, s->spin.w);
        s->valid = 1;
    }
    MassListPostStep();
}

// Adds 1.5 * dt to the step accumulator and runs one step for each 0.0192 it holds (rounded up); after the 11th step
// it zeroes the accumulator and warns once.
void UpdateMinWorld(f32 dt) {
    int n = 0;
    gMinWorldStepTime = gMinWorldStepTime + 1.5f * dt;
    while (gMinWorldStepTime > 0.0f) {
        UpdateMinWorldSlots();
        gMinWorldStepTime = gMinWorldStepTime - 0.0192f;
        if (++n > 10) {
            if (!gMinWorldTimeoutWarned) {
                gMinWorldTimeoutWarned = 1;
                DebugPrint("%s", "minworld: loop timeout!");
            }
            gMinWorldStepTime = 0.0f;
            break;
        }
    }
}

void GetMinWorldSlot(int i, MinWorldSlot* out) { *out = gMinWorldSlots[i]; }

// Applies the car's setup; a slot with no valid body gets a ring frame, else the body is
// reset 3 above the ground where it is.
void SetupMinWorldCar(int i, const CarSetup* car) {
    gMinWorldSlots[i].model_offset = car->modelOffset;
    ApplyCarSetupToPhysics(i, car);
    if (!gMinWorldSlots[i].valid) {
        ResetMinWorldCar(i);
    } else {
        ValMatrix m = gMinWorldSlots[i].frame;
        m.pos.y = 3.0f + GetHeightfieldHeight(0, m.pos.x, m.pos.z);
        ResetMassListCar(i, &m, 30.0f);
    }
}
}
