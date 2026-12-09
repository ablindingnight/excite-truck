// Body corners (0x801ADB44-0x801AE59C): contact points on a rigid body that are pushed out of
// the ground with spring/friction impulses, allocated from a pooled free store. Names are
// guesses apart from the messages.
#include "game/common.h"
#include "game/moduletag.h"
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
void DebugPrint(const char* fmt, ...);
}

extern f32 __float_epsilon[];  // FLT_EPSILON
extern s32 gPhysicsFrame;    // frame counter


static inline void MulVec(RVec3* out, const RVec3* in, const RMat33* m) {
    if (out == in) {
        f32 x = Dot3(in->x, m->x.x, in->y, m->y.x, in->z, m->z.x);
        f32 y = Dot3(in->x, m->x.y, in->y, m->y.y, in->z, m->z.y);
        f32 z = Dot3(in->x, m->x.z, in->y, m->y.z, in->z, m->z.z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m->x.x, in->y, m->y.x, in->z, m->z.x);
        out->y = Dot3(in->x, m->x.y, in->y, m->y.y, in->z, m->z.y);
        out->z = Dot3(in->x, m->x.z, in->y, m->y.z, in->z, m->z.z);
    }
}

static inline void Scale(RVec3* v, f32 s) {
    v->x = v->x * s;
    v->y = v->y * s;
    v->z = v->z * s;
}

static inline void AddScaled(RVec3* v, const RVec3* d, f32 s) {
    v->x = v->x + d->x * s;
    v->y = v->y + d->y * s;
    v->z = v->z + d->z * s;
}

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

u32 lbl_8055E600 = ARGB(0xFF, 0xFF, 0, 0);
CornerPool* gCornerAllocator;

void Corner::Hit(RigidBody* b) {
    const RVec3& c = pos;
    RVec3 hit;
    RVec3 n;
    RVec3 p;
    RVec3 d;
    RVec3 v;
    RVec3 vt;
    RVec3 imp;
    RVec3 fr;
    RVec3 ji;
    u32 flags;
    if (Dot3(c.x, b->mtx.rot.x.y, c.y, b->mtx.rot.y.y, c.z, b->mtx.rot.z.y) > 0.0f) {
        return;
    }
    MulVec(&p, &pos, &b->mtx.rot);
    p.x = p.x + b->mtx.pos.x;
    p.y = p.y + b->mtx.pos.y;
    p.z = p.z + b->mtx.pos.z;
    f32 depth = 0.0f;
    flags = 0;
    int found = QueryGroundAt(b->hint, &hit, &n, &flags, p.x, p.z);
    if (found) {
        d.x = hit.x - p.x;
        d.y = hit.y - p.y;
        d.z = hit.z - p.z;
        depth = PSVECDotProduct((Vec*)&d, (Vec*)&n);
    }
    if (!found || depth > 0.15f) {
        n.x = p.x - b->mtx.pos.x;
        n.y = p.y - b->mtx.pos.y;
        n.z = p.z - b->mtx.pos.z;
        PSVECNormalize((Vec*)&n, (Vec*)&n);
        Scale(&n, -1.0f);
        depth = 0.2f;
    }
    if (depth > 0.0f) {
        b->VelAt(&v, &p);
        f32 vn = PSVECDotProduct((Vec*)&v, (Vec*)&n);
        vt.x = v.x + n.x * -vn;
        vt.y = v.y + n.y * -vn;
        vt.z = v.z + n.z * -vn;
        AddScaled(&vel, &vt, 1.0f / 59.94f);  // one NTSC frame
        f32 mag = PSVECMag((Vec*)&vel);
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
        f32 massv = b->mass;
        f32 c = -3.0f * massv;
        fr.x = vt.x * c;
        fr.y = vt.y * c;
        fr.z = vt.z * c;
        f32 curMass = b->mass;
        f32 c2 = -30.0f * curMass;
        fr.x = fr.x + vel.x * c2;
        fr.y = fr.y + vel.y * c2;
        fr.z = fr.z + vel.z * c2;
        f32 fm = PSVECMag((Vec*)&fr);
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
        b->OnHit(&imp, &p, flags, 0);
        f32 j = CalculateContactImpulse(&b->mtx.pos, &v, &b->worldInvI, &p, &n, b->mass, 0.0f);
        if (j > 0.0f) {
            ji.x = n.x * j;
            ji.y = n.y * j;
            ji.z = n.z * j;
            CollShape* by = b->Shape();
            f32 w = 0.001f > depth ? 0.001f : depth;
            b->Push(by, 0, &ji, &p, flags, 0, 0, w);
            if (b->type == 'PCAR') {
                DebugPrint("%08x: hit corner %f,%f,%f", gPhysicsFrame, p.x, p.y, p.z);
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
        CornerBlock* b = new (pool->name) CornerBlock;
        b->next = pool->head;
        pool->head = b;
    }
    CornerBlock* b = pool->head;
    return &b->corners[b->count++];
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
