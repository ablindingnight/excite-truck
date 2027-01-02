// Collision response and motion for physics objects.
// Push adds a weighted impulse and its turning effect even if the hit cannot be recorded. Each body can
// hold 16 reports from a shared pool of 512. The physics task clears the counts after updating the objects.
// With enough total weight, Update and Flush divide both sums by that weight and multiply by 59.94 to get
// force and torque. Each surviving report goes to the body's own shape, or to the body if the shape is null.
// Update moves bodies such as loose wheels. It adds gravity and checks the contact corners before moving.
// Trucks use Flush instead. It returns force and torque without moving the body. StepCarBodies adds them to
// the truck's solver unless it is stuck. Both paths refresh the volume's pose and collision grid membership.
// ResetState clears motion, removes the body from the grid and stops its contact corners.
// Unused: recording and blending body packets. physreplay.cpp's recording calls are empty and playback stays off.
// A race replay restarts physics.
// Talks to: collvol, phystask, carbody, wheel, corners, sphcoll, phoblist, physreplay.
#include "game/dot.h"
#include <string.h>
#include "game/common.h"
#include "game/phoblist.h"
#include "game/mem.h"
#include "game/vecmul.h"
#include "game/moduletag.h"
#include <revolution/MTX/vec.h>
#include "game/rvec.h"
#include "game/corner.h"
#include "game/rmtx.h"
#include "game/collshape.h"
#include "game/collvol.h"
#include "game/rigid.h"
#include "game/mathutil.h"
#include "game/rotvec.h"
#include "game/units.h"
#include <math.h>




#include "game/mat3_inl.h"

#include "game/rpacket.h"
#include "game/vec3_inl.h"

class RigidBody;
// One pending impulse another shape pushed on the body this step (see Push).
struct ImpRec {
    ImpRec(void);
    CollShape* obj;  // offset 0x0: the pushed body's own shape, null from PushNearbyBodies (notified via slot 0x24)
    // The other shape, or null. Update compares non-null shape pointers when combining reports.
    void* by;    // offset 0x4
    // The impulse times its weight; NotifyAll divides it by the total weight.
    RVec3 v;     // offset 0x8
    // Push's at2 when given, else the point the impulse acts at.
    RVec3 at;    // offset 0x14
    // A surface id (ball.cpp sends 1001).
    int kind;    // offset 0x20
    // The other body in a contact (a CarBody when kind is kSurfaceCar).
    void* c;     // offset 0x24
};

s32 gExternalImpulseCount;
s32 gMaxExternalImpulses;
ImpRec* gExternalImpulses;

// Starts the rigid body with no cell and clears its uses_ground_collision flag.
RigidBody::RigidBody(void) {
    cell = 0;
    uses_ground_collision = 0;
}

// Sets up the collision volume, mass and inertia from the description, clears contacts and cell, then resets state.
void RigidBody::Init(BodyDesc* d) {
    CollVolume::Init(d);
    contacts = 0;
    const RigidDesc* desc = (const RigidDesc*)d;
    SetMass(desc->mass, desc->ix, desc->iy, desc->iz);
    cell = 0;
    ResetState();
}

// Runs CollVolume::Reset before resetting the rigid body's state.
void RigidBody::Reset(void) {
    CollVolume::Reset();
    ResetState();
}

// Clears the motion: velocities, forces, torques, accelerations and pending impulses, with ground collision enabled
// and worldInvI back to invI; takes the body out of its collision cell and stops each contact corner.
void RigidBody::ResetState(void) {
    Corner* c;
    nImp = 0;
    vel.x = 0.0f;
    vel.y = 0.0f;
    vel.z = 0.0f;
    avel.x = 0.0f;
    avel.y = 0.0f;
    avel.z = 0.0f;
    force.x = 0.0f;
    force.y = 0.0f;
    force.z = 0.0f;
    torque.x = 0.0f;
    torque.y = 0.0f;
    torque.z = 0.0f;
    accel.x = 0.0f;
    accel.y = 0.0f;
    accel.z = 0.0f;
    aaccel.x = 0.0f;
    aaccel.y = 0.0f;
    aaccel.z = 0.0f;
    impF.x = 0.0f;
    impF.y = 0.0f;
    impF.z = 0.0f;
    impT.x = 0.0f;
    impT.y = 0.0f;
    impT.z = 0.0f;
    impW = 0.0f;
    ground_collision_enabled = 1;
    memset(imps, 0, sizeof(imps));
    worldInvI = invI;
    if (cell) {
        RemovePhobFromCell(cell, this);
    }
    cell = 0;
    for (c = contacts; c; c = c->next) {
        c->Stop();
    }
}

// Takes the mass in pounds and the three inertia values in pounds and feet squared, stores them in kg and kg m^2 (mass,
// inertia), and sets invMass, invInertia and the diagonal matrix invI to their reciprocals and worldInvI to invI.
void RigidBody::SetMass(f32 mass_lb, f32 ix, f32 iy, f32 iz) {
    f32 siZ;
    f32 siY;
    f32 siX;
    f32 kilogramMass = Lb(mass_lb);
    mass = kilogramMass;
    siX = Ft(Ft(Lb(ix)));
    siY = Ft(Ft(Lb(iy)));
    siZ = Ft(Ft(Lb(iz)));
    inertia.Set(siX, siY, siZ);
    // Build the inverse diagonal from the SI moments.
    invI.Identity();
    invMass = 1.0f / kilogramMass;
    invI.y.y = invI.y.y / siY;
    invI.x.x = invI.x.x / siX;
    invI.z.z = invI.z.z / siZ;
    invInertia.Set(invI.x.x, invI.y.y, invI.z.z);
    worldInvI = invI;
}

// Adds the force and its torque about the body's position ((at - position) x f); a zero force does nothing.
void RigidBody::AddForceAt(const RVec3& f, const RVec3& at) {
    if (!(FAbs(PSVECDotProduct(&f, &f)) <= FLT_EPSILON)) {
        RVec3 r;
        RVec3 t;
        SubtractVec3(&r, at, mtx.pos);
        PSVECCrossProduct(&r, &f, &t);
        AddVec3(&force, force, f);
        AddVec3(&torque, torque, t);
    }
}

// Adds the supplied torque vector to the rigid body's accumulated torque.
void RigidBody::AddTorque(const RVec3& t) {
    AddVec3(&torque, torque, t);
}

// Accumulates a weighted linear impulse v applied at world point at,
// adding weight w to impW, w*v to impF and w*((at - pos) x v) to impT.
void RigidBody::AddImpulse(f32 w, const RVec3& v, const RVec3& at) {
    RVec3 r;
    RVec3 t;
    impW += w;
    impF.AddScaled(v, w);
    SubtractVec3(&r, at, mtx.pos);
    PSVECCrossProduct(&r, &v, &t);
    impT.AddScaled(t, w);
}

// Returns the next external impulse slot and advances the count, or returns null when the global limit is reached.
static inline ImpRec* AllocImp(void) {
    if (gExternalImpulseCount < gMaxExternalImpulses) {
        return &gExternalImpulses[gExternalImpulseCount++];
    }
    return 0;
}

// Apply the push and its turning effect from a collision shape or a corner of the body. A corner can
// push back even when the ground check finds no surface. Record the hit only if the body has fewer
// than 16 hits recorded and the shared list of 512 hits has room.
// Unused: an exploding ball would also push nearby bodies here. No race creates that ball.
void RigidBody::Push(CollShape* obj, void* by, const RVec3* impulse, const RVec3* at, int kind, const RVec3* at2,
                     void* c, f32 weight) {
    if (nImp < 16) {
        ImpRec* p = AllocImp();
        if (p) {
            p->obj = obj;
            p->by = by;
            ScaleVector(&p->v, *impulse, weight);
            if (at2) {
                p->at = *at2;
            } else {
                p->at = *at;
            }
            p->kind = kind;
            p->c = c;
            imps[nImp++] = p;
        }
    }
    AddImpulse(weight, *impulse, *at);
}

// Forgets the pending impulses: zeroes nImp, the weighted sums impF (impulse) and impT (torque) and their weight impW.
void RigidBody::ClearImpulses(void) {
    nImp = 0;
    impF.x = 0.0f;
    impF.y = 0.0f;
    impF.z = 0.0f;
    impT.x = 0.0f;
    impT.y = 0.0f;
    impT.z = 0.0f;
    impW = 0.0f;
}

// Computes velocity at the point as vel plus avel crossed with the offset from mtx.pos to the point.
void RigidBody::VelAt(RVec3* out, const RVec3* point) {
    RVec3 r;
    SubtractVec3(&r, *point, mtx.pos);
    PSVECCrossProduct(&avel, &r, out);
    AddVec3(out, *out, vel);
}

// Writes accel plus aaccel crossed with the offset from mtx.pos to the point.
void RigidBody::AccelAt(RVec3* out, const RVec3* point) {
    RVec3 r;
    SubtractVec3(&r, *point, mtx.pos);
    PSVECCrossProduct(&aaccel, &r, out);
    AddVec3(out, *out, accel);
}

/* Hands each pending impulse, scaled by the total weight, to its object. */
inline void RigidBody::NotifyAll(void) {
    int i;
    for (i = 0; i < nImp; i++) {
        ImpRec* p = imps[i];
        f32 k = 1.0f / impW;
        ScaleVector(&p->v, p->v, k);
        if (p->obj) {
            p->obj->OnImpulse(&p->v, &p->at, p->kind, p->c, p->by);
        } else {
            OnImpulse(&p->v, &p->at, p->kind, p->c, p->by);
        }
    }
}

// Add gravity and check the corners. If the body has an active collision shape and both ground flags are set,
// test the first shape against the ground.
// Process impulses, then move and turn by one tick (1/59.94 s), limiting speed to 300 m/s and spin to 10 rad/s.
// Refresh world inverse inertia, the collision volume and the grid cell.
void RigidBody::Update(void) {
    int i;
    ImpRec* p;
    Corner* c;
    int j;
    f32 inv;
    ImpRec* q;
    RVec3 g;
    RVec3 dr;

    // Apply gravity, evaluate contact corners and ground collision, then average and dispatch impulses.
    g.Set(0.0f, kGravity * -mass, 0.0f);
    force += g;
    for (c = contacts; c; c = c->next) {
        c->Hit(this);
    }
    if (Shape() && ground_collision_enabled && uses_ground_collision) {
        Shape()->CollideGround();
    }
    if (!(FAbs(impW) <= FLT_EPSILON)) {

        inv = 1.0f / impW;
        ScaleVector(&impF, impF, inv);
        ScaleVector(&impT, impT, inv);
        AddScaledVec3(&force, force, impF, kFramesPerSecond);
        AddScaledVec3(&torque, torque, impT, kFramesPerSecond);
        // Combine reports with the same non-null other shape. The record moved into the gap is skipped on this pass.
        for (i = 0; i < nImp; i++) {
            p = imps[i];
            if (p->by) {

                for (j = i + 1; j < nImp; j++) {
                    q = imps[j];
                    if (p->by == q->by) {
                        RVec3 mid;
                        AddVec3(&p->v, p->v, q->v);
                        mid.Set(Lerp(p->at.x, q->at.x, 0.5f), Lerp(p->at.y, q->at.y, 0.5f),
                                Lerp(p->at.z, q->at.z, 0.5f));
                        p->at = mid;
                        imps[j] = imps[--nImp];
                    }
                }
            }
        }
        NotifyAll();
        OnImpulses(&impF, &impT);
        impF.x = 0.0f;
        impF.y = 0.0f;
        impF.z = 0.0f;
        impT.x = 0.0f;
        impT.y = 0.0f;
        impT.z = 0.0f;
    }
    impW = 0.0f;
    nImp = 0;
    // Integrate clamped linear and angular velocity, rotate orientation, and refresh world inverse inertia.
    AddScaledVec3(&vel, vel, force, kFrameTime * invMass);
    ScaleVector(&accel, force, invMass);
    if (PSVECDotProduct(&vel, &vel) > 90000.0f) {
        PSVECNormalize(&vel, &vel);
        ScaleVector(&vel, vel, 300.0f);
    }
    AddScaledVec3(&mtx.pos, mtx.pos, vel, kFrameTime);
    MulVecM(&aaccel, &torque, &worldInvI);
    AddScaledVec3(&avel, avel, aaccel, kFrameTime);
    if (PSVECDotProduct(&avel, &avel) > 100.0f) {
        PSVECNormalize(&avel, &avel);
        ScaleVector(&avel, avel, 10.0f);
    }
    ValMatrix r;

    ScaleVector(&dr, avel, kFrameTime);
    SetRotVec(r.rot, dr);
    Mat3Mul(&mtx.rot, &mtx.rot, &r.rot);
    RMat33 tmp;
    RMat33 rt;
    rt = mtx.rot;
    rt.Transpose();
    Mat3Mul(&tmp, &rt, &invI);
    Mat3Mul(&worldInvI, &tmp, &mtx.rot);
    force.x = 0.0f;
    force.y = 0.0f;
    force.z = 0.0f;
    torque.x = 0.0f;
    torque.y = 0.0f;
    torque.z = 0.0f;
    CollVolume::Update();
    UpdateCell();
}







// Test the first shape, if any, against the ground only if the body uses ground contact and the test is enabled.
// Unless the total impulse weight is zero or nearly zero, convert the weighted averages into force and torque,
// add them to the totals and report each recorded hit. Give the caller both totals and clear them.
// Update the inverse inertia in world coordinates, the collision volume and the body's place in the grid
// without moving the body. Trucks discard both totals when stuck. Loose panels and path-driven obstacles
// skip the shape's ground test.
void RigidBody::Flush(RVec3* out_force, RVec3* out_torque) {
    if (Shape() && ground_collision_enabled && uses_ground_collision) {
        Shape()->CollideGround();
    }
    if (!(FAbs(impW) <= FLT_EPSILON)) {
        f32 inv = 1.0f / impW;
        ScaleVector(&impF, impF, inv);
        ScaleVector(&impT, impT, inv);
        AddScaledVec3(&force, force, impF, kFramesPerSecond);
        AddScaledVec3(&torque, torque, impT, kFramesPerSecond);
        NotifyAll();
        OnImpulses(&impF, &impT);
        impF.x = 0.0f;
        impF.y = 0.0f;
        impF.z = 0.0f;
        impT.x = 0.0f;
        impT.y = 0.0f;
        impT.z = 0.0f;
    }
    nImp = 0;
    impW = 0.0f;
    *out_force = force;
    *out_torque = torque;
    force.x = 0.0f;
    force.y = 0.0f;
    force.z = 0.0f;
    torque.x = 0.0f;
    torque.y = 0.0f;
    torque.z = 0.0f;
    RMat33 tmp;
    RMat33 rt;
    rt = mtx.rot;
    rt.Transpose();
    Mat3Mul(&tmp, &rt, &invI);
    Mat3Mul(&worldInvI, &tmp, &mtx.rot);
    CollVolume::Update();
    UpdateCell();
}

// Copies the pose to mtx, calls Transform, then stores the supplied linear and angular velocities.
void RigidBody::SetState(const ValMatrix* pose, const RVec3& linear_velocity, const RVec3& angular_velocity) {
    mtx = *pose;
    Transform();
    vel = linear_velocity;
    avel = angular_velocity;
}

// Looks up the collision grid cell for mtx.pos and radius; if it differs from cell, removes the body from the old cell
// (if any) and adds it to the new one (if any).
void RigidBody::UpdateCell(void) {
    PhobCell* c = GetPhobCell(&mtx.pos, radius);
    if (c != cell) {
        if (cell) {
            RemovePhobFromCell(cell, this);
        }
        cell = c;
        if (c) {
            AddPhobNodeToCell(c, this);
        }
    }
}

// Unused: copies a packed velocity for the packet reader.
void copy_replay_velocity_bytes(void* dst, const void* src, int n) { CopyBytesForward((u8*)dst, (const u8*)src, n); }

// Unused: applies the packed poses, blends velocity and takes the velocity difference over six ticks for
// acceleration. Both sizes include the velocity and come to 32 bytes.
void RigidBody::ApplyPackets(const RPacket* a, const RPacket* b, f32 t, s32* na, s32* nb) {
    RVec3 va;
    RVec3 vb;
    nImp = 0;
    CollVolume::ApplyPackets(a, b, t, na, nb);
    copy_replay_velocity_bytes(&va, &a->vel, sizeof(va));
    copy_replay_velocity_bytes(&vb, &b->vel, sizeof(vb));
    vel.Set(Lerp(va.x, vb.x, t), Lerp(va.y, vb.y, t), Lerp(va.z, vb.z, t));
    SubtractVec3(&accel, vb, va);
    accel.x *= 1.0f / (6.0f * kFrameTime);
    accel.y *= 1.0f / (6.0f * kFrameTime);
    accel.z *= 1.0f / (6.0f * kFrameTime);
    *nb = 0x20;
    *na = 0x20;
}

// Unused: writes the pose and velocity and returns 32 bytes.
s32 RigidBody::FillPacket(RPacket* packet) {
    CollVolume::FillPacket(packet);
    packet->vel = vel;
    return 0x20;
}

// Applies the hit force at the contact point through AddForceAt, which also accounts for torque.
void RigidBody::OnHit(const RVec3* applied_force, const RVec3* at, int kind, void* c) {
    AddForceAt(*applied_force, *at);
}

// Sets the external impulse capacity, starts the count at zero and allocates that many records.
void AllocExternalImpulseTable(int n) {
    gMaxExternalImpulses = n;
    gExternalImpulseCount = 0;
    gExternalImpulses = new ("ext_imp_tab") ImpRec[n];
}

// Leaves the 512 impulse records for the collision code to fill as it takes slots from the table.
ImpRec::ImpRec(void) {}

// Zeros the external impulse count and capacity and deletes the array without clearing its pointer.
void FreeExternalImpulseTable(void) {
    gExternalImpulseCount = 0;
    gMaxExternalImpulses = 0;
    delete[] gExternalImpulses;
}
