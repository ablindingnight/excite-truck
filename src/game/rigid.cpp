// Rigid bodies (0x8017B0B0-0x8017D378): a collision volume with mass, an inertia tensor, linear and angular
// velocity, accumulated force and torque, and a list of pending impulses (from a pool of 0x28-byte records,
// "ext_imp_tab") that are averaged and applied once per tick, with the hit object notified. Also packs and
// unpacks the velocity into the state packet and keeps the body in its collision-grid cell. Names are guesses
// apart from the strings.
// Base of trucks, obstacles, panels and debris. Talks to: collvol, sphcoll, phoblist.
#include <string.h>
#include "game/common.h"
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

f32 Dot(float, float, float, float, float, float);
extern "C" {
void* GetPhobCell(const void* pos, f32 r);                            // grid cell at
void RemovePhobFromCell(void* cell, void* phob);                             // cell remove
void AddPhobNodeToCell(void* cell, void* body);                             // cell add
}

void* operator new[](size_t size, const char* tag);

extern f32 __float_epsilon[];  // FLT_EPSILON


#include "game/mat3_inl.h"

#include "game/rpacket.h"
#include "game/tscale.h"

// A contact point in body space (corners.cpp); the body keeps its corners in a list.
class RigidBody;
struct ImpRec {
    ImpRec(void);
    CollShape* obj;  // offset 0x0: the pushing shape (notified through its slot 0x24)
    void* by;    // offset 0x4
    RVec3 v;     // offset 0x8
    RVec3 at;    // offset 0x14
    int kind;    // offset 0x20
    void* c;     // offset 0x24
};

s32 gExternalImpulseCount;
s32 gMaxExternalImpulses;
ImpRec* gExternalImpulses;

RigidBody::RigidBody(void) {
    cell = 0;
    uses_ground_collision = 0;
}

void RigidBody::Init(BodyDesc* d) {
    CollVolume::Init(d);
    contacts = 0;
    const RigidDesc* desc = (const RigidDesc*)d;
    SetMass(desc->mass, desc->ix, desc->iy, desc->iz);
    cell = 0;
    ResetState();
}

void RigidBody::Reset(void) {
    CollVolume::Reset();
    ResetState();
}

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
    invI.x.Set(1.0f, 0.0f, 0.0f);
    invI.y.Set(0.0f, 1.0f, 0.0f);
    invI.z.Set(0.0f, 0.0f, 1.0f);
    invMass = 1.0f / kilogramMass;
    invI.y.y = invI.y.y / siY;
    invI.x.x = invI.x.x / siX;
    invI.z.z = invI.z.z / siZ;
    invInertia.Set(invI.x.x, invI.y.y, invI.z.z);
    worldInvI = invI;
}

void RigidBody::AddForceAt(const RVec3& f, const RVec3& at) {
    if (!((f32)__fabs(PSVECDotProduct(&f, &f)) <= __float_epsilon[0])) {
        RVec3 r;
        RVec3 t;
        r.x = at.x - mtx.pos.x;
        r.y = at.y - mtx.pos.y;
        r.z = at.z - mtx.pos.z;
        PSVECCrossProduct(&r, &f, &t);
        force.x += f.x;
        force.y += f.y;
        force.z += f.z;
        torque.x += t.x;
        torque.y += t.y;
        torque.z += t.z;
    }
}

void RigidBody::AddTorque(const RVec3& t) {
    torque.x += t.x;
    torque.y += t.y;
    torque.z += t.z;
}

void RigidBody::AddImpulse(f32 w, const RVec3& v, const RVec3& at) {
    RVec3 r;
    RVec3 t;
    impW += w;
    impF.x += v.x * w;
    impF.y += v.y * w;
    impF.z += v.z * w;
    r.x = at.x - mtx.pos.x;
    r.y = at.y - mtx.pos.y;
    r.z = at.z - mtx.pos.z;
    PSVECCrossProduct(&r, &v, &t);
    impT.x += t.x * w;
    impT.y += t.y * w;
    impT.z += t.z * w;
}

static inline ImpRec* AllocImp(void) {
    if (gExternalImpulseCount < gMaxExternalImpulses) {
        return &gExternalImpulses[gExternalImpulseCount++];
    }
    return 0;
}

void RigidBody::Push(CollShape* obj, void* by, const RVec3* impulse, const RVec3* at, int kind, const RVec3* at2, void* c,
                     f32 weight) {
    if (nImp < 16) {
        ImpRec* p = AllocImp();
        if (p) {
            p->obj = obj;
            p->by = by;
            p->v.x = impulse->x * weight;
            p->v.y = impulse->y * weight;
            p->v.z = impulse->z * weight;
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

void RigidBody::VelAt(RVec3* out, const RVec3* point) {
    RVec3 r;
    r.x = point->x - mtx.pos.x;
    r.y = point->y - mtx.pos.y;
    r.z = point->z - mtx.pos.z;
    PSVECCrossProduct(&avel, &r, out);
    out->x += vel.x;
    out->y += vel.y;
    out->z += vel.z;
}

void RigidBody::AccelAt(RVec3* out, const RVec3* point) {
    RVec3 r;
    r.x = point->x - mtx.pos.x;
    r.y = point->y - mtx.pos.y;
    r.z = point->z - mtx.pos.z;
    PSVECCrossProduct(&aaccel, &r, out);
    out->x += accel.x;
    out->y += accel.y;
    out->z += accel.z;
}





/* Helper name unproven: the body rotation matrix. */
inline RMat33* RigidBody::Rot(void) {
    return &mtx.rot;
}

/* Helper name unproven: the inverse inertia matrix. */
inline RMat33* RigidBody::InvInertia(void) {
    return &invI;
}

/* Helper name unproven: hands each pending impulse, scaled by the total weight, to its object. */
inline void RigidBody::NotifyAll(void) {
    int i;
    for (i = 0; i < nImp; i++) {
        ImpRec* p = imps[i];
        f32 k = 1.0f / impW;
        p->v.x *= k;
        p->v.y *= k;
        p->v.z *= k;
        if (p->obj) {
            p->obj->OnImpulse(&p->v, &p->at, p->kind, p->c, p->by);
        } else {
            OnImpulse(&p->v, &p->at, p->kind, p->c, p->by);
        }
    }
}

void RigidBody::Update(void) {
    int i;
    ImpRec* p;
    RMat33* wi;
    f32 k;
    RMat33* ii;
    Corner* c;
    int j;
    RMat33* rr;
    f32 inv;
    ImpRec* q;
    RVec3 g;
    RVec3 dr;

    g.Set(0.0f, 9.81f * -mass, 0.0f);
    force += g;
    for (c = contacts; c; c = c->next) {
        c->Hit(this);
    }
    if ((nAdded > 0 ? sub[0] : 0) && ground_collision_enabled && uses_ground_collision) {
        (nAdded > 0 ? sub[0] : 0)->CollideGround();
    }
    if (!(FAbs(impW) <= __float_epsilon[0])) {

        inv = 1.0f / impW;
        impF.x *= inv;
        impF.y *= inv;
        impF.z *= inv;
        impT.x *= inv;
        impT.y *= inv;
        impT.z *= inv;
        TAddSTo(&force, &impF, 59.94f);
        TAddSTo(&torque, &impT, 59.94f);
        for (i = 0; i < nImp; i++) {
            p = imps[i];
            if (p->by) {

                for (j = i + 1; j < nImp; j++) {
                    q = imps[j];
                    if (p->by == q->by) {
                        RVec3 mid;
                        p->v.x += q->v.x;
                        p->v.y += q->v.y;
                        p->v.z += q->v.z;
                        mid.Set(Lerp(p->at.x, q->at.x, 0.5f), Lerp(p->at.y, q->at.y, 0.5f), Lerp(p->at.z, q->at.z, 0.5f));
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
    TAddSTo(&vel, &force, 0.0166833512f * invMass);
    TScale(&accel, &force, invMass);
    if (PSVECDotProduct(&vel, &vel) > 90000.0f) {
        PSVECNormalize(&vel, &vel);
        vel.x *= 300.0f;
        vel.y *= 300.0f;
        vel.z *= 300.0f;
    }
    TAddSTo(&mtx.pos, &vel, 0.0166833512f);
    MulVecM(&aaccel, &torque, &worldInvI);
    TAddSTo(&avel, &aaccel, 0.0166833512f);
    if (PSVECDotProduct(&avel, &avel) > 100.0f) {
        PSVECNormalize(&avel, &avel);
        avel.x *= 10.0f;
        avel.y *= 10.0f;
        avel.z *= 10.0f;
    }
    {
        ValMatrix r;

        TScale(&dr, &avel, 0.0166833512f);
        SetRotVec(r.rot, dr);
        {
            rr = Rot();
            RMat33* rotation = &r.rot;
            Mat3Mul(rr, rr, rotation);
        }
    }
    {
        RMat33 tmp;
        RMat33 rt;
        rt = mtx.rot;
        rt.Transpose();
        {
            ii = InvInertia();
            RMat33* rtp = &rt;
            RMat33* tp = &tmp;
            Mat3Mul(tp, rtp, ii);
        }
        {
            wi = &worldInvI;
            rr = Rot();
            Mat3Mul(wi, &tmp, rr);
        }
    }
    force.x = 0.0f;
    force.y = 0.0f;
    force.z = 0.0f;
    torque.x = 0.0f;
    torque.y = 0.0f;
    torque.z = 0.0f;
    CollVolume::Update();
    UpdateCell();
}







void RigidBody::Flush(RVec3* out_force, RVec3* out_torque) {
    RMat33* ii;
    RMat33* wi;
    RMat33* rr;
    if ((nAdded > 0 ? sub[0] : 0) && ground_collision_enabled && uses_ground_collision) {
        (nAdded > 0 ? sub[0] : 0)->CollideGround();
    }
    if (!(FAbs(impW) <= __float_epsilon[0])) {
        int i;
        f32 inv = 1.0f / impW;
        impF.x *= inv;
        impF.y *= inv;
        impF.z *= inv;
        impT.x *= inv;
        impT.y *= inv;
        impT.z *= inv;
        TAddSTo(&force, &impF, 59.94f);
        TAddSTo(&torque, &impT, 59.94f);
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
    {
        RMat33 tmp;
        RMat33 rt;
        rt = mtx.rot;
        rt.Transpose();
        {
            ii = InvInertia();
            RMat33* rtp = &rt;
            RMat33* tp = &tmp;
            Mat3Mul(tp, rtp, ii);
        }
        {
            wi = &worldInvI;
            rr = Rot();
            Mat3Mul(wi, &tmp, rr);
        }
    }
    CollVolume::Update();
    UpdateCell();
}

void RigidBody::SetState(const ValMatrix* pose, const RVec3& linear_velocity, const RVec3& angular_velocity) {
    mtx = *pose;
    Transform();
    vel = linear_velocity;
    avel = angular_velocity;
}

void RigidBody::UpdateCell(void) {
    void* c = GetPhobCell(&mtx.pos, radius);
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

extern "C" void copy_replay_velocity_bytes(u8* dst, const u8* src, int n) { CopyBytesForward(dst, src, n); }

void RigidBody::ApplyPackets(f32 t, const RPacket* a, const RPacket* b, s32* na, s32* nb) {
    RVec3 va;
    RVec3 vb;
    nImp = 0;
    CollVolume::ApplyPackets(t, a, b, na, nb);
    copy_replay_velocity_bytes((u8*)&va, (u8*)&a->vel, 12);
    copy_replay_velocity_bytes((u8*)&vb, (u8*)&b->vel, 12);
    vel.Set(Lerp(va.x, vb.x, t), Lerp(va.y, vb.y, t), Lerp(va.z, vb.z, t));
    accel.x = vb.x - va.x;
    accel.y = vb.y - va.y;
    accel.z = vb.z - va.z;
    accel.x *= 1.0f / (6.0f * 0.016683351f);
    accel.y *= 1.0f / (6.0f * 0.016683351f);
    accel.z *= 1.0f / (6.0f * 0.016683351f);
    *nb = 0x20;
    *na = 0x20;
}

s32 RigidBody::FillPacket(RPacket* packet) {
    CollVolume::FillPacket(packet);
    packet->vel = vel;
    return 0x20;
}

void RigidBody::OnHit(const RVec3* applied_force, const RVec3* at, int kind, void* c) { AddForceAt(*applied_force, *at); }

extern "C" void AllocExternalImpulseTable(int n) {
    gMaxExternalImpulses = n;
    gExternalImpulseCount = 0;
    gExternalImpulses = new ("ext_imp_tab") ImpRec[n];
}

ImpRec::ImpRec(void) {}

extern "C" void FreeExternalImpulseTable(void) {
    gExternalImpulseCount = 0;
    gMaxExternalImpulses = 0;
    delete[] gExternalImpulses;
}
