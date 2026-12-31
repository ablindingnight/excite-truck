// Body corners: contact points on a rigid body that are pushed out of
// the ground with spring/friction impulses, allocated from a pooled free store.
// Allocation tag "corner-alloc". Talks to: rigid, ground, sphcoll.
#include "game/sphcoll.h"
#include "game/ground.h"
#include "game/mem.h"
#include "game/physics.h"
#include "game/common.h"
#include "game/log.h"
#include "game/vecmul.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/rvec.h"
#include "game/corner.h"
#include "game/collvol.h"
#include "game/rigid.h"
#include "macros.h"
#include <revolution/MTX.h>
#include "game/mathutil.h"
#include "game/vec3_inl.h"
#include "game/corners.h"







struct CornerBlock {
    // Starts an empty corner block with no next block.
    CornerBlock(void) {
        count = 0;
        next = 0;
    }
    CornerBlock* next;    // offset 0x0
    // Corners taken from this block; AllocateCornerFromPool starts a new block at 64.
    s32 count;            // offset 0x4
    Corner corners[64];   // offset 0x8
};

struct CornerPool {
    // Starts with an empty block list and keeps the supplied name pointer for block allocations.
    CornerPool(const char* n) {
        head = 0;
        name = n;
    }
    // DestroyCornerPool deletes each linked block here before deleting the pool.
    void FreeAll(void) {
        while (head) {
            CornerBlock* next = head->next;
            delete head;
            head = next;
        }
    }
    // Newest block, the one corners are taken from; older ones follow by next.
    CornerBlock* head;  // offset 0x0
    const char* name;   // offset 0x4
};


CornerPool* gCornerAllocator;

// Pushes the body back from the ground at this contact corner (nothing when the corner's offset points up in world
// space): measures how deep the corner is below the ground and applies a spring force with capped friction through
// OnHit and a contact impulse through Push. Above the ground it clears vel.
void Corner::Hit(RigidBody* body) {
    const RVec3& c = pos;
    RVec3 hit;
    RVec3 n;
    RVec3 world_pos;
    RVec3 d;
    RVec3 point_velocity;
    RVec3 tangent_velocity;
    RVec3 imp;
    RVec3 fr;
    RVec3 normal_impulse;
    s32 material;
    if (Dot3(c.x, body->mtx.rot.x.y, c.y, body->mtx.rot.y.y, c.z, body->mtx.rot.z.y) > 0.0f) {
        return;
    }
    // Transform downward-facing corner to world space and measure terrain penetration depth and normal.
    MulVecM(&world_pos, &pos, &body->mtx.rot);
    AddVec3(&world_pos, world_pos, body->mtx.pos);
    f32 depth = 0.0f;
    material = 0;
    int found = QueryGroundAt(body->hint, &hit, &n, &material, world_pos.x, world_pos.z);
    if (found) {
        SubtractVec3(&d, hit, world_pos);
        depth = PSVECDotProduct(&d, &n);
    }
    if (!found || depth > 0.15f) {
        SubtractVec3(&n, world_pos, body->mtx.pos);
        PSVECNormalize(&n, &n);
        ScaleVector(&n, n, -1.0f);
        depth = 0.2f;
    }
    // Compute spring-damped normal and clamped friction forces, apply hit effects, and push the body out.
    if (depth > 0.0f) {
        body->VelAt(&point_velocity, &world_pos);
        f32 vn = PSVECDotProduct(&point_velocity, &n);
        AddScaledVec3(&tangent_velocity, point_velocity, n, -vn);
        AddScaledVec3(&vel, vel, tangent_velocity, kFrameTime);  // one NTSC frame
        f32 mag = PSVECMag(&vel);
        if (mag > 0.02f) {
            f32 s = 0.02f / mag;
            ScaleVector(&vel, vel, s);
        }
        f32 k;
        if (FAbs(damping) <= FLT_EPSILON) {
            k = depth * spring * (vn < 0.0f ? 1.0f : 0.2f);
        } else {
            k = depth * spring - vn * damping;
            k = MaxF(0.0f, k);
        }
        ScaleVector(&imp, n, k);
        ScaleVector(&fr, tangent_velocity, -3.0f * body->Mass());
        AddScaledVec3(&fr, fr, vel, -30.0f * body->Mass());
        f32 fm = PSVECMag(&fr);
        f32 lim = k * friction;
        lim = MaxF(lim, 4.45f);
        if (fm > lim) {
            f32 s = lim / fm;
            ScaleVector(&fr, fr, s);
        }
        AddVec3(&imp, imp, fr);
        body->OnHit(&imp, &world_pos, material, 0);
        f32 j = CalculateContactImpulse(&body->mtx.pos, &point_velocity, &body->worldInvI, &world_pos, &n, body->mass,
                                        0.0f);
        if (j > 0.0f) {
            ScaleVector(&normal_impulse, n, j);
            CollShape* by = body->Shape();
            f32 w = MaxF(0.001f, depth);
            body->Push(by, 0, &normal_impulse, &world_pos, material, 0, 0, w);
            if (body->type == 'PCAR') {
                DebugPrint("%08x: hit corner %f,%f,%f", gPhysicsFrame, world_pos.x, world_pos.y, world_pos.z);
            }
        }
    } else {
        vel.x = 0.0f;
        vel.y = 0.0f;
        vel.z = 0.0f;
    }
}

// Sets the corner's velocity to zero on all three axes.
void Corner::Stop(void) {
    vel = RVec3(0.0f, 0.0f, 0.0f);
}

// Hands out the next corner of gCornerAllocator's newest block, first adding a block of 64 when it is full or absent.
Corner* AllocateCornerFromPool(void) {
    CornerPool* pool = gCornerAllocator;
    if (!pool->head || pool->head->count == 64) {
        CornerBlock* block = new (pool->name) CornerBlock;
        block->next = pool->head;
        pool->head = block;
    }
    CornerBlock* block = pool->head;
    return &block->corners[block->count++];
}

// Creates the shared corner pool before race physics starts its three passes over the body stream.
void InitializeCornerPool(void) { gCornerAllocator = new ("corner-alloc") CornerPool("corners"); }

// CleanupRaceSession frees the corner pool if present and clears the global allocator pointer.
void DestroyCornerPool(void) {
    CornerPool* pool = gCornerAllocator;
    if (pool) {
        pool->FreeAll();
        delete pool;
    }
    gCornerAllocator = 0;
}
