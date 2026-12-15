// Body corners (0x801ADB44-0x801AE59C): contact points on a rigid body that are pushed out of
// the ground with spring/friction impulses, allocated from a pooled free store. Names are
// guesses apart from the messages.
// Allocation tag "corner-alloc". Talks to: rigid, ground, sphcoll.
#include "game/common.h"
#include "game/log.h"
#include "game/vecmul.h"
#include "game/tadds.h"
#include "game/tscale.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/rvec.h"
#include "game/corner.h"
#include "game/collvol.h"
#include "game/rigid.h"
#include "macros.h"
#include <revolution/MTX.h>
#include "game/mathutil.h"

extern "C" {
int QueryGroundAt(s16* hint, RVec3* hit, RVec3* n, u32* flags, f32 x, f32 z);  // ground contact under a point
f32 CalculateContactImpulse(const RVec3* pos, const RVec3* vel, const RMat33* invI, const RVec3* at, const RVec3* n, f32 mass, f32 e);  // contact impulse
}

extern f32 __float_epsilon[];  // FLT_EPSILON
extern s32 gPhysicsFrame;    // frame counter





struct CornerBlock {
    CornerBlock(void) {
        count = 0;
        next = 0;
    }
    CornerBlock* next;    // offset 0x0
    s32 count;            // offset 0x4
    Corner corners[64];   // offset 0x8
};

struct CornerPool {
    CornerPool(const char* n) {
        head = 0;
        name = n;
    }
    void FreeAll(void) {
        while (head) {
            CornerBlock* next = head->next;
            delete head;
            head = next;
        }
    }
    CornerBlock* head;  // offset 0x0
    const char* name;   // offset 0x4
};

void* operator new(size_t size, const char* name);

CornerPool* gCornerAllocator;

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
    u32 flags;
    if (Dot3(c.x, body->mtx.rot.x.y, c.y, body->mtx.rot.y.y, c.z, body->mtx.rot.z.y) > 0.0f) {
        return;
    }
    MulVecM(&world_pos, &pos, &body->mtx.rot);
    world_pos.x = world_pos.x + body->mtx.pos.x;
    world_pos.y = world_pos.y + body->mtx.pos.y;
    world_pos.z = world_pos.z + body->mtx.pos.z;
    f32 depth = 0.0f;
    flags = 0;
    int found = QueryGroundAt(body->hint, &hit, &n, &flags, world_pos.x, world_pos.z);
    if (found) {
        d.x = hit.x - world_pos.x;
        d.y = hit.y - world_pos.y;
        d.z = hit.z - world_pos.z;
        depth = PSVECDotProduct(&d, &n);
    }
    if (!found || depth > 0.15f) {
        n.x = world_pos.x - body->mtx.pos.x;
        n.y = world_pos.y - body->mtx.pos.y;
        n.z = world_pos.z - body->mtx.pos.z;
        PSVECNormalize(&n, &n);
        TScale(&n, &n, -1.0f);
        depth = 0.2f;
    }
    if (depth > 0.0f) {
        body->VelAt(&point_velocity, &world_pos);
        f32 vn = PSVECDotProduct(&point_velocity, &n);
        tangent_velocity.x = point_velocity.x + n.x * -vn;
        tangent_velocity.y = point_velocity.y + n.y * -vn;
        tangent_velocity.z = point_velocity.z + n.z * -vn;
        TAddS(&vel, &vel, &tangent_velocity, 1.0f / 59.94f);  // one NTSC frame
        f32 mag = PSVECMag(&vel);
        if (mag > 0.02f) {
            f32 s = 0.02f / mag;
            vel.x = vel.x * s;
            vel.y = vel.y * s;
            vel.z = vel.z * s;
        }
        f32 k;
        if ((f32)__fabs(damping) <= __float_epsilon[0]) {
            k = depth * spring * (vn < 0.0f ? 1.0f : 0.2f);
        } else {
            k = depth * spring - vn * damping;
            k = 0.0f > k ? 0.0f : k;
        }
        imp.x = n.x * k;
        imp.y = n.y * k;
        imp.z = n.z * k;
        f32 massv = body->mass;
        f32 c = -3.0f * massv;
        fr.x = tangent_velocity.x * c;
        fr.y = tangent_velocity.y * c;
        fr.z = tangent_velocity.z * c;
        f32 curMass = body->mass;
        f32 c2 = -30.0f * curMass;
        fr.x = fr.x + vel.x * c2;
        fr.y = fr.y + vel.y * c2;
        fr.z = fr.z + vel.z * c2;
        f32 fm = PSVECMag(&fr);
        f32 lim = k * friction;
        lim = MAX(lim, 4.45f);
        if (fm > lim) {
            f32 s = lim / fm;
            fr.x = fr.x * s;
            fr.y = fr.y * s;
            fr.z = fr.z * s;
        }
        imp.x = imp.x + fr.x;
        imp.y = imp.y + fr.y;
        imp.z = imp.z + fr.z;
        body->OnHit(&imp, &world_pos, flags, 0);
        f32 j = CalculateContactImpulse(&body->mtx.pos, &point_velocity, &body->worldInvI, &world_pos, &n, body->mass, 0.0f);
        if (j > 0.0f) {
            normal_impulse.x = n.x * j;
            normal_impulse.y = n.y * j;
            normal_impulse.z = n.z * j;
            CollShape* by = body->Shape();
            f32 w = 0.001f > depth ? 0.001f : depth;
            body->Push(by, 0, &normal_impulse, &world_pos, flags, 0, 0, w);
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

void Corner::Stop(void) {
    RVec3 zero;
    zero.x = 0.0f;
    zero.y = 0.0f;
    zero.z = 0.0f;
    vel = zero;
}

extern "C" {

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

void InitializeCornerPool(void) { gCornerAllocator = new ("corner-alloc") CornerPool("corners"); }

void DestroyCornerPool(void) {
    CornerPool* pool = gCornerAllocator;
    if (pool) {
        pool->FreeAll();
        delete pool;
    }
    gCornerAllocator = 0;
}

}  // extern "C"
