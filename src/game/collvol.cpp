// Collision volumes: a physics object's set of collision shapes with its world transform (and last
// frame's), plus the box volume ("box-volume" shapes). Some CollVolume virtuals live in the
// neighbouring physics object unit.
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

// Starts the volume on description d (type d->kind) with no shapes; Inits such as RigidBody's and PhobStatic's call it.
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

// Resets the volume and its shapes, rebuilding world with prev set equal to it (RigidBody::Reset calls it; it is also
// a PhobStatic's own Reset, which ResetRacePhysics calls).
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

// Unused collision volume slot. It does nothing and is separate from both physics update passes.
void CollVolume::vf18(void) {}

// Unused packet playback helper. Copies bytes forward for the two 12-byte positions before blending.
void CopyBytes(void* dst, const void* src, int n) { CopyBytesForward((u8*)dst, (const u8*)src, n); }


// Unused packet decoder. Maps 0 through 65535 to -2 pi through 2 pi for each rotation component in both poses.
static inline f32 Deq(u16 u, f32 lo, f32 hi) { return LerpRange(0.0f, 65535.0f, lo, hi, u); }




void LerpRMtx(ValMatrix* out, const ValMatrix* a, const ValMatrix* b, f32 t);

// Places the volume between two packed states that FillPacket wrote, from cur at t 0 toward b at t 1, then runs
// Transform and sets both sizes to 0x14. RigidBody::ApplyPackets calls it.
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

// The base volume has no work after the update pass. Derived bodies can supply their own post-update step.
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

s32 CollVolume::FillPacket(RPacket* p) {
    RVec3 v;
    p->pos = mtx.pos;
    MtxToRotVec(mtx.rot, &v);
    p->rot[0] = 0.5f + LerpRange(-2.0f * M_PI, 2.0f * M_PI, 0.0f, 65535.0f, v.x);
    p->rot[1] = 0.5f + LerpRange(-2.0f * M_PI, 2.0f * M_PI, 0.0f, 65535.0f, v.y);
    p->rot[2] = 0.5f + LerpRange(-2.0f * M_PI, 2.0f * M_PI, 0.0f, 65535.0f, v.z);
    return 0x14;
}

// Transforms a local point to world space with the body rotation and position, without the volume offset.
void CollVolume::Xform(RVec3* out, const RVec3* in) {
    MulVecM(out, in, &mtx.rot);
    AddVec3(out, *out, mtx.pos);
}

// Unused STAT factory. The constructor adds no setup. Init would copy the transform and add a box only for shape 0.
PhobStatic::PhobStatic(void) {}

// Inits a static volume from d, a BoxVolDesc: takes its mtx and, for shape 0, adds one BoxShape of its half sizes;
// any other shape logs "Collision volume:  Not supported" and gets none.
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

// Lerps all 12 floats of a (rot and pos) toward b by t into out, then rebuilds an orthonormal rot from the
// normalized x and z: y = z cross x, z = x cross y. (CollVolume::ApplyPackets calls it.)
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
