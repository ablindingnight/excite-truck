// Collision shapes for physics objects in Excite Race, Challenge, Versus and Tutorial. Init starts empty.
// AddShape records each shape and grows the enclosing radius. SetActive changes how many shapes collision sees.
// It does not change IsActive. Even a parked loose wheel stays on the physics update list with its shape hidden.
// Transform saves the previous world pose, then rotates the local offset into the body frame's world position.
// For an active rigid body it calls UpdatePosition on all owned shapes. Reset brings both poses together.
// FillDrawState blends them by the physics tick fraction for drawing. Replays run physics again from controls.
// Unused: body packet coding and blending (empty recorder, playback stays off), vf18 and vf38 (no calls),
// PhobStatic's box (no STAT message) and Xform (trailer hitches only, no event has flag 0x400 or 0x1000).
// Talks to: phystask, rigid, physcol, collshape, ground.
#include "game/quat.h"
#include "game/common.h"
#include "game/mem.h"
#include "game/vecmul.h"
#include "game/ground.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <revolution/MTX/vec.h>
#include "game/collshape.h"
#include "game/rmtx.h"
#include "game/collvol.h"
#include "game/shapes.h"
#include "game/mathutil.h"
#include "game/rotvec.h"
#include <math.h>
#include "game/vec3_inl.h"



// Static box volume description read by PhobStatic::Init.
struct BoxVolDesc : BodyDesc {
    // Unused (nothing makes a 'STAT' description): the volume's frame, copied to mtx by Init.
    ValMatrix mtx;     // offset 0x8
    // Unused: 0 gives one box shape; any other value gives no shape.
    s32 shape;    // offset 0x38
    // Unused: the box's half sizes for shape 0.
    RVec3 half;   // offset 0x3C
};

struct RVec3;

struct RPacket;

#include "game/phobstatic.h"



#include "game/rpacket.h"


// Clears desc, resets mtx to identity, calls Transform and resets hint.
CollVolume::CollVolume(void) {
    desc = 0;
    mtx.Identity();
    Transform();
    ResetGroundHint(hint);
}

// Saves the stream's byte offset into the draw buffer before the new collision volume is initialized.
void CollVolume::SetStatePacketOffset(s32 packet_offset) { draw_state_offset = packet_offset; }

// Starts the volume on description d (type d->kind) with no shapes. RigidBody::Init calls it.
void CollVolume::Init(BodyDesc* d) {
    desc = d;
    offset.x = 0.0f;
    offset.y = 0.0f;
    offset.z = 0.0f;
    nAdded = 0;
    nSub = 0;
    radius = 0.0f;
    type = d->kind;
    packet_flags = 0;
    mtx.Identity();
    ResetGroundHint(hint);
}

// RigidBody::Reset calls this to reset every owned shape, make prev match the rebuilt world and reset the hint.
void CollVolume::Reset(void) {
    int i;
    packet_flags = 0;
    for (i = 0; i < nSub; i++) {
        sub[i]->Reset();
    }
    Transform();
    prev = world;
    ResetGroundHint(hint);
}

// CollShape::Reset (inline, game/collshape.h): the kept copy is in this unit, the first linked one whose vtable
// needs it.

// Frees every collision shape still on the object's list at destruction, even those hidden from collision checks.
// Objects reserved for broken sign pieces store their shapes inside themselves and clear their lists first.
CollVolume::~CollVolume(void) {
    int i;
    for (i = 0; i < nSub; i++) {
        delete sub[i];
    }
}

// Appends the shape to the sub shape list and raises the volume's radius to the shape's radius when that is larger.
void CollVolume::AddShape(CollShape* shape) {
    int n = nAdded;
    sub[n] = shape;
    nSub = nAdded = n + 1;
    f32 r = shape->Radius();
    radius = MaxF(radius, r);
}

// Unused: collision volume slot. It does nothing and is separate from both physics update passes.
void CollVolume::vf18(void) {}

// Unused: packet playback helper. Copies bytes forward for the two 12-byte positions before blending.
void CopyBytes(void* dst, const void* src, int n) { CopyBytesForward((u8*)dst, (const u8*)src, n); }


// Unused: packet decoder. Maps 0 through 65535 to -2 pi through 2 pi for each rotation component in both poses.
static inline f32 Deq(u16 u, f32 lo, f32 hi) { return LerpRange(0.0f, 65535.0f, lo, hi, u); }




void LerpRMtx(ValMatrix* out, const ValMatrix* a, const ValMatrix* b, f32 t);

// Unused: blends from cur to b, runs Transform and sets both sizes to 20 bytes for the pose alone.
// RigidBody::ApplyPackets then accounts for velocity, raising both sizes to 32 bytes.
void CollVolume::ApplyPackets(const RPacket* cur, const RPacket* b, f32 t, s32* cur_size, s32* prev_size) {
    ValMatrix cur_frame;
    ValMatrix prev_frame;
    RVec3 cur_rotation;
    RVec3 prev_rotation;
    CopyBytes(&cur_frame.pos, &cur->pos, 12);
    CopyBytes(&prev_frame.pos, &b->pos, 12);
    cur_rotation.Set(Deq(cur->rot[0], -2.0f * M_PI, 2.0f * M_PI), Deq(cur->rot[1], -2.0f * M_PI, 2.0f * M_PI),
                     Deq(cur->rot[2], -2.0f * M_PI, 2.0f * M_PI));
    prev_rotation.Set(Deq(b->rot[0], -2.0f * M_PI, 2.0f * M_PI), Deq(b->rot[1], -2.0f * M_PI, 2.0f * M_PI),
                      Deq(b->rot[2], -2.0f * M_PI, 2.0f * M_PI));
    SetRotVec(cur_frame.rot, cur_rotation);
    SetRotVec(prev_frame.rot, prev_rotation);
    LerpRMtx(&mtx, &cur_frame, &prev_frame, t);
    Transform();
    *prev_size = 0x14;
    *cur_size = 0x14;
}

// Refreshes the world transform and previous pose. Only active rigid bodies also update their subvolumes here.
void CollVolume::Update(void) { Transform(); }

// Runs but does nothing. Several derived bodies call this empty base hook during their own updates.
void CollVolume::PostUpdate(void) {}


// Moves world to prev and rebuilds world from mtx and offset; an active rigid body also updates its shapes' positions.
void CollVolume::Transform(void) {
    prev = world;
    MulVecM(&world.pos, &offset, &mtx.rot);
    AddVec3(&world.pos, world.pos, mtx.pos);
    world.rot = mtx.rot;
    if (IsActive() && IsRigidBody()) {
        int i;
        for (i = 0; i < nSub; i++) {
            sub[i]->UpdatePosition();
        }
    }
}

// CollShape::UpdatePosition (inline, game/collshape.h): the kept copy is in this unit.

// Unused: packs position and three rotation components into the 20-byte body pose record.
s32 CollVolume::FillPacket(RPacket* p) {
    RVec3 v;
    p->pos = mtx.pos;
    MtxToRotVec(mtx.rot, &v);
    p->rot[0] = 0.5f + LerpRange(-2.0f * M_PI, 2.0f * M_PI, 0.0f, 65535.0f, v.x);
    p->rot[1] = 0.5f + LerpRange(-2.0f * M_PI, 2.0f * M_PI, 0.0f, 65535.0f, v.y);
    p->rot[2] = 0.5f + LerpRange(-2.0f * M_PI, 2.0f * M_PI, 0.0f, 65535.0f, v.z);
    return 0x14;
}

// Unused: maps a hitch point to world space using the body pose without the volume offset.
void CollVolume::Xform(RVec3* out, const RVec3* in) {
    MulVecM(out, in, &mtx.rot);
    AddVec3(out, *out, mtx.pos);
}

// Unused: STAT. The constructor adds no setup. Init would copy the transform and add a box only for shape 0.
PhobStatic::PhobStatic(void) {}

// Unused: takes BoxVolDesc's pose and adds one box for shape 0. Other values get a silent DebugPrint and no box.
void PhobStatic::Init(BodyDesc* d) {
    CollVolume::Init(d);
    const BoxVolDesc* desc = (const BoxVolDesc*)d;
    mtx = desc->mtx;
    Transform();
    switch (desc->shape) {
    case 0: {
        BoxShape* box = new ("box-volume") BoxShape(&mtx, desc->half.x, desc->half.y, desc->half.z);
        AddShape(box);
        break;
    }
    default:
        DebugPrint("Collision volume:  Not supported");
        break;
    }
}

// Unused: ApplyPackets would blend all 12 floats, then rebuild the axes from normalized X and Z using cross products.
void LerpRMtx(ValMatrix* out, const ValMatrix* a, const ValMatrix* b, f32 t) {
    int i;
    f32* o = &out->rot.x.x;
    const f32* p = &a->rot.x.x;
    const f32* q = &b->rot.x.x;
    RVec3 z;
    RVec3 y;
    RVec3 x;
    for (i = 0; i < 12; i++) {
        o[i] = p[i] + t * (q[i] - p[i]);
    }
    PSVECNormalize(&out->rot.x, &out->rot.x);
    PSVECNormalize(&out->rot.y, &out->rot.y);
    PSVECNormalize(&out->rot.z, &out->rot.z);
    x.Set(out->rot.x.x, out->rot.x.y, out->rot.x.z);
    z.Set(out->rot.z.x, out->rot.z.y, out->rot.z.z);
    PSVECCrossProduct(&z, &x, &y);
    PSVECNormalize(&x, &x);
    PSVECNormalize(&y, &y);
    PSVECCrossProduct(&x, &y, &z);
    out->rot.x = x;
    out->rot.y = y;
    out->rot.z = z;
}
