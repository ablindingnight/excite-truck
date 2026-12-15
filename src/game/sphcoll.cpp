// Collision volumes (0x80198F64-0x801A520C): spheres, flat spheres, sphere groups
// ("SphereGroupPart") and their parts, the mesh-backed track collision ("track.msh"), bounds and
// debug drawing, and the per-type collide dispatch ("Unsupported collision type: Sphere-%x"). Names
// are guesses apart from the strings.
// Also boxes and meshes; the collide dispatch produces contacts and friction impulses.
// Talks to: pmesh, rigid, collvol, carlisten, masslist, ground, dbgdraw.
#include "game/common.h"
#include "game/phystask.h"
#include "game/res.h"
#include "game/ground.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/red2.h"
#include <revolution/MTX/vec.h>
#include <math.h>
// NOTE (legitimate source): this unit owns CollShapeIface's table, so it switches the novtable macro off (see game/collshape.h).
#define COLLSHAPE_IFACE_DECL
#include "game/collshape.h"
#include "game/rvec.h"
#include "game/rigid.h"
#include "game/shapes.h"
#include "game/springcar.h"
#include "game/solgroup.h"
#include "game/corner.h"
#include <string.h>
#include "game/byteswap.h"

#define F32(p, o) (*(f32*)((u8*)(p) + (o)))

#include "game/pvec3a.h"
#include "game/mathutil.h"
#include "game/vecmul.h"
#include "game/psys.h"
#include "game/units.h"
#include "game/tscale.h"

// o = c + d * k
// Helpers unproven (names and existence): one constant load for three products, variable-first operands.
// A float field read through a pointer (a getter in the original; found by the permuter).
static inline f32 LoadF(const f32* f) { return *f; }
static inline void MulAdd(f32* o, const f32* c, const f32* d, f32 k) {
    o[0] = c[0] + d[0] * k;
    o[1] = c[1] + d[1] * k;
    o[2] = c[2] + d[2] * k;
}

// A box corner built component-wise (its constructor arguments are evaluated z, y, x).
// BoxCorner: rvec.h's RVec3.

static inline RVec3 VMin(const RVec3& a, const RVec3& b) {
    return RVec3(MinF(a.x, b.x), MinF(a.y, b.y), MinF(a.z, b.z));
}

static inline RVec3 VMax(const RVec3& a, const RVec3& b) {
    return RVec3(MaxF(a.x, b.x), MaxF(a.y, b.y), MaxF(a.z, b.z));
}


// CFrame: rmtx.h's RMtx.




#include "game/w3.h"

extern "C" void OnCarHitStaticObject(u8* p, const RVec3* contact_point, void* f, const RVec3* impulse);

// A rotation plus a translation.
// Xform: common.h's PlainValMatrix (it was Mat3x3 f32 m[9] + XVec3 f32 v[3]).

class VEx;

// A bounding plane: unit normal plus distance.

extern "C" {
void FindSphereMeshContacts(u8* mesh, const RVec3* pos, RVec3* hits, int* count, u32 mesh_frame, f32 radius);
void DropAttachedVolumeToGround(StaticCollObject* obj);
}

extern "C" {
void HandleCarHitSObj(u8*, const RVec3*, void*);  // (SObj*, const Vec*, Car*) in soevent.cpp
void ProcessCarEvent(u8* p, const RVec3* c, void* f, const RVec3* b);
}

// The per-volume cached values cleared on reset.
struct SphCache {
    u8 pad0[0x64];  // offset 0x0
    f32 v[24];      // offset 0x64
};

extern s32 gPhysicsFrame;
extern "C" void SetRagdollShapeParams(RagdollShape* ragdoll, f32 r, u32 a, u32 b);

// A collision shape (CollShape family: destructor at 0x08, Push friction, Radius 0x3C).
class VEx {
public:
    virtual ~VEx(void);
    virtual void v0C(void);
    virtual void v10(void);
    virtual void v14(void);
    virtual void v18(const char* a, const char* b);
    virtual void v1C(const RVec3& imp, const RVec3& at, u32 a, u32 b);  // push
    virtual void v20(u32 who, const RVec3& f, const RVec3& at, u32 a, u32 b, u32 c, f32 w);  // friction
    virtual void v24(void);
    virtual void v28(void);
    virtual void v2C(void);
    virtual u8* v30(void);
    virtual void v34(u8* q);
    virtual void v38(void);
    virtual f32 v3C(void);  // bounding radius
    virtual void v40(int surface);  // SetSurface
    virtual void v44(void);
    virtual void v48(const RVec3* f, const RVec3* at, int kind, void* c);  // RigidBody::OnHit
    virtual void v4C(void);
    virtual u8* v50(void);
    virtual u8* v54(void);
};

#define VE(p) ((VEx*)(p))


extern "C" {
void DrawDebugSphere(u8* c, f32 r, u32 color);
void ScaleAndDrawDebugFrame(u8* m, f32 a, f32 b, f32 c, u32 color);
void SwapPMesh(u8* mesh);
void ReleasePMesh(u8* mesh);
void DrawPMeshWireframe(u8* mesh, u32 xf);
u8* LoadPMesh(const char* name);
int RaycastPMesh(u8* m, const RVec3* org, const RVec3* dir, f32* t, RVec3* nrm);  // pmesh.cpp (PMesh*, PVec3: same layouts)
int ReleaseResourceWithCallback(void* a, void (*fn)(void*, void*), void* b);
void NotifyListenersObjectAdded(u8* p);
void NotifyListenersObjectRemoved(u8* p);
int CollideSphereWithPoint(CollShape* shape, const f32* sphere_center, const RVec3* contact_point, u32 a, u32 b, f32 sphere_radius);
int CollideSpheresAt(CollShape* shape, const f32* sphere_center, CollShape* other_shape, const f32* other_center, u32 a, u32 b, f32 sphere_radius, f32 other_radius);
int CollideSphereCapsule(CollShape* shape, u8* sphere_center, TubeShape* tube, f32 sphere_radius);
void ResolveSphereGroundCollision(CollShape* shape, const f32* sphere_center, f32* slip, f32 sphere_radius);
int IntersectRaySphere(const f32* from, const f32* dir, f32* t, f32* normal, const f32* sphere_center, f32 sphere_radius);
// CollShape and its interface are declared in game/collshape.h.

void NotifyStaticObjectRemoved(StaticCollObject* obj);
void NotifyStaticObjectAdded(StaticCollObject* obj);
void NotifySolGroupRemoved(void* resource, void* user);
void SetStaticCollEnabled(StaticCollObject* obj, u32 enabled);
}

void* operator new(size_t size, const char* tag);
void operator delete(void* p);

u8* gTrackCollisionMesh;  // track collision mesh
u8 gRingVsBoxWarned;
u8 gRingVsRagdollWarned;


// One penetrated face or edge: push direction and depth.
struct PolyPush {
    RVec3 n;  // offset 0x0
    f32 d;    // offset 0xC
};


extern "C" {

// Sphere (centre c, radius r, moving along vel) against a polyhedron volume. In the volume's frame it
// collects every face the sphere reaches (allowing for its motion) and every rounded edge it cuts into,
// pushes the centre out by their depth-weighted average and returns the contact point, depth and normal.
int CollideSpherePolyhedron(const f32* sphere_center, u32 world, f32* hit, f32* depth, f32* normal, const RVec3& vel, f32 sphere_radius) {
    f32 d;
    f32 x;
    f32 m;
    f32 dep;
    PolyPlane* plane;
    PolyCurve* curve;
    PolyPush* q;
    f32 t;
    f32 sum;
    RMtx* g;
    f32 y;
    u8* o;
    f32 k;
    f32 a;
    RMtx* f;
    int count;
    f32 pen;
    f32 z;
    f32 sq;
    f32 inv;
    o = (u8*)world;
    f = ((PolyShape*)o)->frame;
    RVec3 local_center;
    local_center.x = sphere_center[0] - f->pos.x;
    local_center.y = sphere_center[1] - f->pos.y;
    local_center.z = sphere_center[2] - f->pos.z;
    {
        x = Dot3(local_center.x, f->rot.x.x, local_center.y, f->rot.x.y, local_center.z, f->rot.x.z);
        y = Dot3(local_center.x, f->rot.y.x, local_center.y, f->rot.y.y, local_center.z, f->rot.y.z);
        z = Dot3(local_center.x, f->rot.z.x, local_center.y, f->rot.z.y, local_center.z, f->rot.z.z);
        local_center.x = x;
        local_center.y = y;
        local_center.z = z;
    }
    RVec3 lo = ((PolyShape*)o)->lo;
    RVec3 hi = ((PolyShape*)o)->hi;
    if (local_center.x > hi.x + sphere_radius || local_center.y > hi.y + sphere_radius || local_center.z > hi.z + sphere_radius || local_center.x < lo.x - sphere_radius || local_center.y < lo.y - sphere_radius ||
        local_center.z < lo.z - sphere_radius) {
        return 0;
    }
    RVec3 local_velocity;
    MulVecT(&local_velocity, &vel, &((PolyShape*)o)->frame->rot);
    sum = 0.0f;
    count = 0;
    PolyPush push[9];

    plane = ((PolyShape*)o)->planes;
    for (int i = 0; i < ((PolyShape*)o)->n; plane++, i++) {
        a = AbsD(PSVECDotProduct(&local_velocity, &plane->n));
        f32 distance = PSVECDotProduct(&local_center, &plane->n) - plane->d;
        d = distance + a;
        if (d >= 0.001f) {
            sum += d * d;
            q = &push[count++];
            q->n = plane->n;
            q->d = d;
        }
    }
    curve = ((PolyShape*)o)->curves;
    for (int i = 0; i < ((PolyShape*)o)->num_curves; curve++, i++) {
        RVec3 dd;
        dd.x = local_center.x - curve->center.x;
        dd.y = local_center.y - curve->center.y;
        dd.z = local_center.z - curve->center.z;
        t = -PSVECDotProduct(&dd, &curve->axis);
        dd.x += curve->axis.x * t;
        dd.y += curve->axis.y * t;
        dd.z += curve->axis.z * t;
        m = PSVECMag(&dd);
        pen = curve->radius - m;
        if (m > 0.01f && pen > 0.001f) {
            q = &push[count++];
            sum += pen * pen;
            q->n.x = dd.x * (-1.0f / m);
            q->n.y = dd.y * (-1.0f / m);
            q->n.z = dd.z * (-1.0f / m);
            q->d = pen;
        }
    }
    if (count == 0) {
        return 0;
    }
    inv = 1.0f / sum;
    RVec3 projected_center = local_center;
    q = push;
    for (; count > 0; count--, q++) {
        sq = q->d * q->d;
        k = -q->d * (inv * sq);
        projected_center.x += q->n.x * k;
        projected_center.y += q->n.y * k;
        projected_center.z += q->n.z * k;
    }
    RVec3 w;
    g = ((PolyShape*)o)->frame;
    MulVecM(&w, &projected_center, &g->rot);
    w.x += g->pos.x;
    w.y += g->pos.y;
    w.z += g->pos.z;
    RVec3 contact_delta;
    contact_delta.x = w.x - sphere_center[0];
    contact_delta.y = w.y - sphere_center[1];
    contact_delta.z = w.z - sphere_center[2];
    m = PSVECMag(&contact_delta);
    dep = sphere_radius - m;
    *depth = dep;
    if (dep > 0.0f) {

        hit[0] = w.x;
        hit[1] = w.y;
        k = -1.0f / m;
        hit[2] = w.z;
        normal[0] = contact_delta.x * k;
        normal[1] = contact_delta.y * k;
        normal[2] = contact_delta.z * k;
        return 1;
    }
    return 0;
}

// Friction impulse at contact point pt (normal n) between volumes a and b: the opposing tangential
// relative velocity, scaled by -1000 and clamped to half of mu * (a's + b's friction).
void ComputeFrictionImpulse(RVec3* out, const RVec3* contact_point, const RVec3* normal, CollShape* shape, CollShape* other_shape, f32 friction_scale) {
    RVec3 normal_velocity;
    RVec3 rel;
    RVec3 shape_velocity;
    RVec3 other_velocity;
    RVec3 f;
    RigidBody* shape_body = (RigidBody*)shape->owner;
    RigidBody* other_body = (RigidBody*)other_shape->owner;
    if (shape_body) {
        shape_body->VelAt(&shape_velocity, contact_point);
    } else {
        shape_velocity.x = 0.0f;
        shape_velocity.y = 0.0f;
        shape_velocity.z = 0.0f;
    }
    if (other_body) {
        other_body->VelAt(&other_velocity, contact_point);
    } else {
        other_velocity.x = 0.0f;
        other_velocity.y = 0.0f;
        other_velocity.z = 0.0f;
    }
    rel.x = shape_velocity.x - other_velocity.x;
    rel.y = shape_velocity.y - other_velocity.y;
    rel.z = shape_velocity.z - other_velocity.z;
    f32 d = PSVECDotProduct(normal, &rel);
    normal_velocity.x = normal->x * d;
    normal_velocity.y = normal->y * d;
    normal_velocity.z = normal->z * d;
    rel.x = rel.x - normal_velocity.x;
    rel.y = rel.y - normal_velocity.y;
    rel.z = rel.z - normal_velocity.z;
    f.x = rel.x;
    f.y = rel.y;
    f.z = rel.z;
    f.x *= -1000.0f;
    f.y *= -1000.0f;
    f.z *= -1000.0f;
    f32 mag = PSVECMag(&f);
    f32 fb = other_shape->skin;
    f32 fa = shape->skin;
    f32 lim = 0.5f * friction_scale * (fa + fb);
    if (mag > lim) {
        f32 k = lim / mag;
        f.x *= k;
        f.y *= k;
        f.z *= k;
    }
    *out = f;
}

void NotifyCarHitWall(u8* car_obj, void* wall) {
    u32 t = ((CollVolume*)car_obj)->type;
    if (t == 'PCAR' || t == 'ACAR') {
        ((SpringCar*)car_obj)->HitWall((WallObj*)wall);
    }
}

void GetMassListWheelPos(int car, int wheel, PVec3A* out);                       // wheel position (masslist.cpp)
void BlendCarContact(int car, int wheel, const RVec3* at, const PVec3A* n);  // wheel contact (masslist.cpp)

static inline int IsCarObj(const u8* obj) {
    if (obj) {
        switch (((const CollVolume*)obj)->type) {
        case 'ACAR':
        case 'CAR ':
        case 'NCAR':
        case 'PCAR':
            return 1;
        }
    }
    return 0;
}

static inline f32 ClampExt(f32 v, f32 e) {
    if (e < v) {
        v = e;
    }
    return v > -e ? v : -e;
}

extern f32 __float_epsilon[];  // FLT_EPSILON
void ProcessCollisionResponse(u8* p, u8* q, const PlainRVec3& at, const PlainRVec3& f, const PlainRVec3& n, u32 a);  // collision sound

// The race rules object (GetGameMode) seen through its car-hit hook.
class HitRules {
public:
    virtual ~HitRules(void);  // 0x08 (the arena master GameMode: slot 0 is its destructor)
    virtual void vf0C(void);
    virtual void vf10(void);
    virtual void vf14(void);
    virtual void vf18(void);
    virtual void vf1C(void);
    virtual void vf20(void);
    virtual void vf24(void);
    virtual void vf28(void);
    virtual void vf2C(void);
    virtual void vf30(void);
    virtual void vf34(void);
    virtual void vf38(void);
    virtual void vf3C(void);
    virtual void vf40(void);
    virtual void vf44(void);
    virtual void vf48(void);
    virtual void vf4C(void);
    virtual void vf50(void);
    virtual void vf54(void);
    virtual void vf58(void);
    virtual void vf5C(void);
    virtual void vf60(void);
    virtual void vf64(void);
    virtual void vf68(void);
    virtual void vf6C(void);
    virtual void vf70(void);
    virtual void vf74(void);
    virtual void vf78(void);
    virtual void vf7C(void);
    virtual void vf80(void);
    virtual void vf84(void);
    virtual void vf88(void);
    virtual void vf8C(void);
    virtual void vf90(void);
    virtual void vf94(void);
    virtual void vf98(void);
    virtual void CarHit(u8* car, s32 kind, u8* vol);  // 0x9C
};

// The current-player context a volume's owner exposes (v30): read, switched to a car, restored.
class PlayerCtx {
public:
    virtual void vf08(void);
    virtual void vf0C(void);
    virtual void vf10(void);
    virtual int Get(void);       // 0x14
    virtual void Set(int ctx);  // 0x18
};

extern "C" {
HitRules* GetGameMode(void);
f32 GetTreeHitImpulseScale(u8* car);
void DestroyTree(PlayerCtx* tree, int car);
}

// Resolves one contact between volumes p and q at point x along normal n (pointing into p) with compression s:
// volumes tagged 1000+ only report the touch; otherwise a spring push at heights clamped to +-5 ft, and while
// closing, the restitution and clamped friction impulses through both bodies' inverse inertia, plus a car-hit
// event for hard enough player crashes.
static inline f32 InvMass(f32 m) { return 1.0f / m; }

static inline f32 VDot(const RVec3* a, const RVec3* b) { return PSVECDotProduct(a, b); }

void ResolveShapeContact(CollShape* shape, CollShape* other_shape, const RVec3* contact_point, const RVec3* normal, u32 a, u32 b, f32 penetration, f32 u, f32 v) {
    RVec3 pa;
    RVec3 pq;
    RVec3 imp;
    RVec3 shape_velocity;
    RVec3 other_velocity;
    RVec3 rel;
    RVec3 fr;
    RVec3 ra;
    RVec3 rb;
    RVec3 tt;
    RVec3 ca;
    RVec3 cb;
    RVec3 ia;
    RVec3 ib;
    RVec3 ta;
    RVec3 tb;
    RVec3 J;
    RVec3 tv;
    RVec3 tt2;
    RVec3 ca2;
    RVec3 cb2;
    RVec3 ia2;
    RVec3 ib2;
    RVec3 ta2;
    RVec3 tb2;
    RMtx* fp;
    RMtx* fq;
    RigidBody* pb;
    RigidBody* qb;
    s32 shape_surface = shape->surface;
    s32 other_surface = other_shape->surface;
    fp = shape->frame;
    fq = other_shape->frame;
    pb = (RigidBody*)shape->owner;
    qb = (RigidBody*)other_shape->owner;
    if (other_surface == 0x3EA) {
        NotifyCarHitWall((u8*)pb, other_shape);
        return;
    }
    if (other_surface >= 1000 && pb && IsCarObj((u8*)pb)) {
        GetGameMode()->CarHit((u8*)pb, other_surface, (u8*)other_shape);
    }
    if (other_surface >= 1000 || shape_surface >= 1000) {
        VE(shape)->v1C(RVec3(0.0f, 0.0f, 0.0f), *contact_point, other_surface, (u32)qb);
        VE(other_shape)->v1C(RVec3(0.0f, 0.0f, 0.0f), *contact_point, shape_surface, (u32)pb);
        VE(other_shape)->v20((u32)shape, RVec3(0.0f, 0.0f, 0.0f), *contact_point, other_surface, (u32)contact_point, (u32)pb, 0.001f);
        VE(shape)->v20((u32)other_shape, RVec3(0.0f, 0.0f, 0.0f), *contact_point, shape_surface, (u32)contact_point, (u32)qb, 0.001f);
        return;
    }
    pa.x = contact_point->x;
    pa.y = contact_point->y;
    pa.z = contact_point->z;
    pq.x = contact_point->x;
    pq.y = contact_point->y;
    pq.z = contact_point->z;
    if (pb && qb) {
        f32 ha = MaxF(MinF(In(60.0f), shape->frame->pos.y - contact_point->y), -In(60.0f));
        f32 hb = MaxF(MinF(In(60.0f), other_shape->frame->pos.y - contact_point->y), -In(60.0f));
        pa.y = contact_point->y + 0.95f * ha;
        pq.y = contact_point->y + 0.95f * hb;
    }
    if (pb) {
        pb->VelAt(&shape_velocity, contact_point);
    } else {
        shape_velocity.x = 0.0f;
        shape_velocity.y = 0.0f;
        shape_velocity.z = 0.0f;
    }
    if (qb) {
        qb->VelAt(&other_velocity, contact_point);
    } else {
        other_velocity.x = 0.0f;
        other_velocity.y = 0.0f;
        other_velocity.z = 0.0f;
    }
    rel.x = shape_velocity.x - other_velocity.x;
    rel.y = shape_velocity.y - other_velocity.y;
    rel.z = shape_velocity.z - other_velocity.z;
    f32 vn = PSVECDotProduct(&rel, normal);
    f32 st = MaxF(shape->stiff, other_shape->stiff);
    if (vn > 0.0f) {
        st *= 0.8f;
    }
    f32 k = penetration * st;
    if (k > 222500.0f) {
        k = 222500.0f;
    }
    f32 kk = 0.5f * k;
    imp.x = normal->x * kk;
    imp.y = normal->y * kk;
    imp.z = normal->z * kk;
    fr.x = 0.0f;
    fr.y = 0.0f;
    fr.z = 0.0f;
    ComputeFrictionImpulse(&fr, contact_point, normal, shape, other_shape, k);
    RVec3* rp = &rel;
    imp.x += fr.x;
    imp.y += fr.y;
    imp.z += fr.z;
    ra.x = contact_point->x - fp->pos.x;
    ra.y = contact_point->y - fp->pos.y;
    ra.z = contact_point->z - fp->pos.z;
    rb.x = contact_point->x - fq->pos.x;
    rb.y = contact_point->y - fq->pos.y;
    rb.z = contact_point->z - fq->pos.z;
    if (vn < 0.0f) {
        PSVECCrossProduct(&ra, normal, &ca);
        PSVECCrossProduct(&rb, normal, &cb);
        if (pb) {
            MulVecM(&ia, &ca, &pb->worldInvI);
        } else {
            ia.x = 0.0f;
            ia.y = 0.0f;
            ia.z = 0.0f;
        }
        PSVECCrossProduct(&ia, &ra, &ta);
        if (qb) {
            MulVecM(&ib, &cb, &qb->worldInvI);
        } else {
            ib.x = 0.0f;
            ib.y = 0.0f;
            ib.z = 0.0f;
        }
        PSVECCrossProduct(&ib, &rb, &tb);
        tt.x = ta.x + tb.x;
        tt.y = ta.y + tb.y;
        tt.z = ta.z + tb.z;
        f32 ima = pb ? InvMass(((RigidBody*)pb)->mass) : 0.0f;
        f32 imb = qb ? InvMass(((RigidBody*)qb)->mass) : 0.0f;
        f32 e = 0.0f;
        if (-vn < Mph(20.0f)) {
            e = 0.2f;
        }
        f32 j = -(1.0f + e) * PSVECDotProduct(rp, normal) / (ima + imb + VDot(normal, &tt));
        J.x = normal->x * j;
        J.y = normal->y * j;
        J.z = normal->z * j;
        f32 fq2 = other_shape->skin;
        f32 fp2 = shape->skin;
        f32 mu = 0.5f * (fp2 + fq2);
        tv.x = rel.x + normal->x * -vn;
        tv.y = rel.y + normal->y * -vn;
        tv.z = rel.z + normal->z * -vn;
        f32 tl = PSVECMag(&tv);
        if (tl > 0.05f) {
            f32 inv = 1.0f / MaxF(tl, 0.05f);
            tv.x *= inv;
            tv.y *= inv;
            tv.z *= inv;
            PSVECCrossProduct(&ra, &tv, &ca2);
            PSVECCrossProduct(&rb, &tv, &cb2);
            if (pb) {
                MulVecM(&ia2, &ca2, &pb->worldInvI);
            } else {
                ia2.x = 0.0f;
                ia2.y = 0.0f;
                ia2.z = 0.0f;
            }
            PSVECCrossProduct(&ia2, &ra, &ta2);
            if (qb) {
                MulVecM(&ib2, &cb2, &qb->worldInvI);
            } else {
                ib2.x = 0.0f;
                ib2.y = 0.0f;
                ib2.z = 0.0f;
            }
            PSVECCrossProduct(&ib2, &rb, &tb2);
            tt2.x = ta2.x + tb2.x;
            tt2.y = ta2.y + tb2.y;
            tt2.z = ta2.z + tb2.z;
            f32 jt = -1.0f * PSVECDotProduct(rp, &tv) / (ima + imb + VDot(&tv, &tt2));
            jt = ClampExt(jt, (f32)__fabs(j * mu));
            J.x = J.x + tv.x * jt;
            J.y = J.y + tv.y * jt;
            J.z = J.z + tv.z * jt;
        }
        f32 w = 1.0f;
        if (pb && IsCarObj((u8*)pb) && (u32)(other_surface - 0x73) <= 1) {
            int fast = 1;
            if (!((CarBody*)pb)->f25C8) {
                bool big = ((CarBody*)pb)->turboTimeLeft > __float_epsilon[0];
                if (!big) {
                    fast = 0;
                }
            }
            if ((fast || other_surface == 0x74) && PSVECDotProduct(&J, &J) >= 10000.0f &&
                ((CarBody*)pb)->speed > Mph(15.0f) && other_shape->GetData()) {
                f32 sc = GetTreeHitImpulseScale((u8*)pb);
                J.x *= sc;
                J.y *= sc;
                J.z *= sc;
                PlayerCtx* ctx = (PlayerCtx*)other_shape->GetData();
                int was = ctx->Get();
                DestroyTree(ctx, ((CarBody*)pb)->index);
                int now = ctx->Get();
                if (was && !now) {
                    ctx->Set(was);
                    OnCarHitStaticObject(other_shape->data, contact_point, pb, &J);
                    ctx->Set(now);
                }
            }
        }
        VE(shape)->v20((u32)other_shape, J, pa, other_shape->surface, (u32)contact_point, (u32)qb, w);
        J.x *= -1.0f;
        J.y *= -1.0f;
        J.z *= -1.0f;
        VE(other_shape)->v20((u32)shape, J, pq, shape->surface, (u32)contact_point, (u32)pb, w);
        if (a) {
            ProcessCollisionResponse((u8*)a, (u8*)b, *contact_point, J, *normal, other_shape->surface);
        } else {
            ProcessCollisionResponse((u8*)shape, (u8*)other_shape, *contact_point, J, *normal, other_shape->surface);
        }
    }
    VE(shape)->v1C(imp, pa, other_shape->surface, (u32)qb);
    imp.x *= -1.0f;
    imp.y *= -1.0f;
    imp.z *= -1.0f;
    VE(other_shape)->v1C(imp, pq, shape->surface, (u32)pb);
}

u32 CollShape::GetData(void) {
    return (u32)this->data; }


// Contact between p and q along n; volumes without an owner hand the test to q with the normal flipped.
void DispatchSphereContact(CollShape* shape, CollShape* other_shape, const RVec3* contact_point, const RVec3* normal, u32 a, u32 b, f32 penetration, f32 u, f32 v) {
    if (shape->owner || a) {
        ResolveShapeContact(shape, other_shape, contact_point, normal, a, b, penetration, u, v);
    } else {
        RVec3 m;
        TScale(&m, normal, -1.0f);
        ResolveShapeContact(other_shape, shape, contact_point, &m, b, a, penetration, v, u);
    }
}

f32 CalculateContactImpulse(const u8* com, const RVec3* contact_velocity, const u8* iinv, const RVec3* contact_point, const f32* normal, f32 mass, f32 restitution);
void ProcessCollisionResponse(u8* p, u8* q, const PlainRVec3& at, const PlainRVec3& f, const PlainRVec3& n, u32 a);  // collision sound

// Sphere (c, r) of p against the point at: a spring push along the normal, then friction from the body.
int CollideSphereWithPoint(CollShape* shape, const f32* sphere_center, const RVec3* contact_point, u32 a, u32 b, f32 sphere_radius) {
    PVec3A d;
    PVec3A n;
    RVec3 vel;
    RVec3 imp;
    RVec3 fr;
    d.v[0] = sphere_center[0] - contact_point->x;
    d.v[1] = sphere_center[1] - contact_point->y;
    d.v[2] = sphere_center[2] - contact_point->z;
    f32 len = PSVECMag((const Vec*)d.v);
    RigidBody* rb = (RigidBody*)shape->owner;
    if (len > 0.001f && len < sphere_radius) {
        f32 pen = sphere_radius - len;
        f32 inv = 1.0f / len;
        n.v[0] = d.v[0] * inv;
        n.v[1] = d.v[1] * inv;
        n.v[2] = d.v[2] * inv;
        rb->VelAt(&vel, contact_point);
        f32 k = pen * shape->stiff;
        PSVECDotProduct(&vel, (const Vec*)n.v);
        imp.x = n.v[0] * k;
        imp.y = n.v[1] * k;
        imp.z = n.v[2] * k;
        VE(shape)->v1C(imp, *contact_point, a, 0);
        f32 f = CalculateContactImpulse((u8*)&rb->mtx.pos, &vel, (u8*)&rb->worldInvI, contact_point, n.v, ((RigidBody*)rb)->mass, 0.3f);
        if (f > 0.0f) {
            fr.x = n.v[0] * f;
            fr.y = n.v[1] * f;
            fr.z = n.v[2] * f;
            f32 w = MaxF(0.001f, pen);
            VE(shape)->v20(b, fr, *contact_point, a, 0, 0, w);
            ProcessCollisionResponse((u8*)shape, 0, *contact_point, fr, *(PlainRVec3*)n.v, a);
        }
        return 1;
    }
    return 0;
}

void SphereCollidePoint(u8* sphere, u32 contact_point, u32 b, u32 c) { CollideSphereWithPoint((CollShape*)sphere, &((SphereShape*)sphere)->world_center.x, (RVec3*)contact_point, b, c, ((SphereShape*)sphere)->radius); }

extern f32 __float_epsilon[];  // FLT_EPSILON


// Sphere (c, r) of p against sphere (d, s) of q: reports the contact (normal flattened in y) to the
// volume that has an owner.
int CollideSpheresAt(CollShape* shape, const f32* sphere_center, CollShape* other_shape, const f32* other_center, u32 a, u32 b, f32 sphere_radius, f32 other_radius) {
    PVec3A dd;
    PVec3A n;
    PVec3A at;
    dd.v[0] = sphere_center[0] - other_center[0];
    dd.v[1] = sphere_center[1] - other_center[1];
    dd.v[2] = sphere_center[2] - other_center[2];
    f32 radius_sum = sphere_radius + other_radius;
    int hit = 0;
    if (AbsFloat(dd.v[0]) < radius_sum && FAbs(dd.v[2]) < radius_sum && FAbs(dd.v[1]) < radius_sum) {
        f32 dist = PSVECMag((const Vec*)dd.v);
        if (!(FAbs(dist) <= __float_epsilon[0])) {
            f32 pen = other_radius + (-dist + sphere_radius);
            if (pen > 0.0f) {
                f32 inv = 1.0f / dist;
                n.v[0] = dd.v[0] * inv;
                n.v[1] = dd.v[1] * inv;
                n.v[2] = dd.v[2] * inv;
                n.v[1] *= 0.2f;
                PSVECNormalize((const Vec*)n.v, (Vec*)n.v);
                f32 k = -0.5f * ((sphere_radius + dist) - other_radius);
                at.v[0] = sphere_center[0] + n.v[0] * k;
                at.v[1] = sphere_center[1] + n.v[1] * k;
                at.v[2] = sphere_center[2] + n.v[2] * k;
                if (shape->owner) {
                    DispatchSphereContact(shape, other_shape, (const RVec3*)at.v, (RVec3*)n.v, a, b, pen, 0.0f, 0.0f);
                } else {
                    n.v[0] *= -1.0f;
                    n.v[1] *= -1.0f;
                    n.v[2] *= -1.0f;
                    DispatchSphereContact(other_shape, shape, (const RVec3*)at.v, (RVec3*)n.v, a, b, pen, 0.0f, 0.0f);
                }
                hit = 1;
            }
        }
    }
    return hit;
}

extern "C" int ProjectPointToGround(s16* hint, const f32* at, RVec3* pos, RVec3* n, int* surf, f32 maxDist);

// Sphere (centre c, radius r) on the ground: every track-mesh hit pushes via CollideSphereWithPoint; then the
// ground contact gives a spring impulse, a clamped friction force (with d, the slip accumulator, nudged
// by the tangential velocity), a spin damping torque and the bounce/sound events. Off the ground d is cleared.
void ResolveSphereGroundCollision(CollShape* shape, const f32* sphere_center, f32* slip, f32 sphere_radius) {
    RVec3 hits[64];
    RVec3 pt;
    RVec3 nrm;
    RVec3 dv;
    RVec3 v;
    RVec3 imp;
    RVec3 tangent_velocity;
    RVec3 f;
    RVec3 t;
    RVec3 fr;
    int n;
    int surf;
    RigidBody* o = (RigidBody*)shape->owner;
    if (gTrackCollisionMesh) {
        n = 64;
        FindSphereMeshContacts(gTrackCollisionMesh, (const RVec3*)sphere_center, hits, &n, 0, sphere_radius);
        RVec3* h = hits;
        for (int i = 0; i < n; h++, i++) {
            CollideSphereWithPoint(shape, sphere_center, h, 0x6E, 0, sphere_radius);
        }
    }
    if (ProjectPointToGround(o->hint, sphere_center, &pt, &nrm, &surf, sphere_radius)) {
        f32 dx = sphere_center[0] - pt.x;
        f32 dy = sphere_center[1] - pt.y;
        f32 dz = sphere_center[2] - pt.z;
        dv.x = dx;
        dv.y = dy;
        dv.z = dz;
        f32 depth = sphere_radius - PSVECDotProduct(&nrm, &dv);
        o->VelAt(&v, &pt);
        f32 k = depth * shape->stiff;
        f32 vn = -PSVECDotProduct(&v, &nrm);
        f32 ny = nrm.y;
        f32 nx = nrm.x;
        imp.x = nx * k;
        imp.y = ny * k;
        imp.z = nrm.z * k;
        tangent_velocity.x = v.x + nx * vn;
        tangent_velocity.y = v.y + ny * vn;
        tangent_velocity.z = v.z + nrm.z * vn;
        MulAdd(slip, slip, &tangent_velocity.x, 0.016683351f);
        f32 dm = PSVECMag((const Vec*)slip);
        if (dm > 0.02f) {
            f32 s = 0.02f / dm;
            slip[0] *= s;
            slip[1] *= s;
            slip[2] *= s;
        }
        TScale(&f, &tangent_velocity, -75000.0f);
        const f32 value = -2400.0f;
        f32 mass = ((RigidBody*)o)->mass;
        f32 m = mass * value;
        f.x = f.x + slip[0] * m;
        f.y = f.y + slip[1] * m;
        f.z = f.z + slip[2] * m;
        f32 fm = PSVECMag(&f);
        f32 lim = k * shape->skin;
        lim = lim > 0.02f ? lim : 0.02f;
        if (fm > lim) {
            f32 s = lim / fm;
            f.x *= s;
            f.y *= s;
            f.z *= s;
        }
        imp.x += f.x;
        imp.y += f.y;
        imp.z += f.z;
        f32 w = -PSVECDotProduct(&o->avel, &nrm);
        w = 0.1f * (w * k);
        t.x = nrm.x * w;
        t.y = nrm.y * w;
        t.z = nrm.z * w;
        o->AddTorque(t);
        VE(shape)->v1C(imp, pt, surf, 0);
        f32 e = 0.33f * CalculateContactImpulse((u8*)&o->mtx.pos, &v, (u8*)&o->worldInvI, &pt, &nrm.x, ((RigidBody*)o)->mass, 0.0f);
        if (e > 0.0f) {
            fr.x = nrm.x * e;
            fr.y = nrm.y * e;
            fr.z = nrm.z * e;
            f32 ww = MaxF(0.001f, depth);
            VE(shape)->v20(0, fr, pt, surf, 0, 0, ww);
            ProcessCollisionResponse((u8*)shape, 0, pt, fr, nrm, surf);
        }
    } else {
        slip[0] = 0.0f;
        slip[1] = 0.0f;
        slip[2] = 0.0f;
    }
}

int CollideSphereSphere(SphereShape* sphere, SphereShape* other_sphere, u32 a, u32 b) {
    f32 s = other_sphere->radius;
    return CollideSpheresAt(sphere, &sphere->world_center.x, other_sphere, &other_sphere->world_center.x, a, b, sphere->radius, s);
}

// Sphere (centre c, radius r) against the side of tube q: in tube space, within the half length and off
// the axis, a contact at the tube surface with the radial normal.
int CollideSphereTubeSide(CollShape* shape, const f32* sphere_center, TubeShape* tube, f32 sphere_radius) {
    RMtx* f = tube->frame;
    RVec3 local_center;
    local_center.x = sphere_center[0] - f->pos.x;
    local_center.y = sphere_center[1] - f->pos.y;
    local_center.z = sphere_center[2] - f->pos.z;
    f32 x = Dot3(local_center.x, f->rot.x.x, local_center.y, f->rot.x.y, local_center.z, f->rot.x.z);
    f32 y = Dot3(local_center.x, f->rot.y.x, local_center.y, f->rot.y.y, local_center.z, f->rot.y.z);
    f32 z = Dot3(local_center.x, f->rot.z.x, local_center.y, f->rot.z.y, local_center.z, f->rot.z.z);
    local_center.x = x;
    local_center.y = y;
    local_center.z = z;
    f32 len = tube->half;
    if (local_center.z < len && local_center.z > -len) {
        f32 dist = (f32)sqrt(Sq(local_center.x) + Sq(local_center.y));
        if (!((f32)__fabs(dist) <= __float_epsilon[0])) {
            f32 R = tube->rad;
            sphere_radius += -dist + R;
            if (sphere_radius > 0.0f) {
                RVec3 cc;
                cc.x = sphere_center[0];
                cc.y = sphere_center[1];
                cc.z = sphere_center[2];
                RVec3 ct;
                ct.x = f->pos.x;
                ct.y = f->pos.y;
                ct.z = f->pos.z;
                RVec3 s;
                RVec3 w;
                RVec3 world_normal;
                RVec3 n;
                RVec3 nn;
                s.x = local_center.x;
                s.y = local_center.y;
                s.z = 0.0f;
                f32 k = (tube->rad - sphere_radius) / dist;
                s.x *= k;
                s.z = local_center.z;
                s.y *= k;
                RMtx* m = tube->frame;
                MulVecM(&w, &s, &m->rot);
                w.x += m->pos.x;
                w.y += m->pos.y;
                w.z += m->pos.z;
                n.x = local_center.x;
                n.y = local_center.y;
                n.z = 0.0f;
                PSVECNormalize(&n, &n);
                MulVecM(&world_normal, &n, &tube->frame->rot);
                nn = world_normal;
                DispatchSphereContact(shape, tube, &w, &nn, 0, 0, sphere_radius, 0.0f, 0.0f);
                return 1;
            }
        }
    }
    return 0;
}


// l = (p - frame origin) in the frame's axes.
static inline void ToBoxSpace(RVec3* local_point, const RVec3* world_point, const RMtx* box_frame) {
    f32 dx = world_point->x - box_frame->pos.x;
    f32 dy = world_point->y - box_frame->pos.y;
    f32 dz = world_point->z - box_frame->pos.z;
    local_point->x = Dot3(dx, box_frame->rot.x.x, dy, box_frame->rot.x.y, dz, box_frame->rot.x.z);
    local_point->y = Dot3(dx, box_frame->rot.y.x, dy, box_frame->rot.y.y, dz, box_frame->rot.y.z);
    local_point->z = Dot3(dx, box_frame->rot.z.x, dy, box_frame->rot.z.y, dz, box_frame->rot.z.z);
}

// Clamps box-space point l into the box of half extents ext.
static inline void ClampToBox(RVec3* local_point, const RVec3* ext) {
    local_point->x = MaxF(MinF(ext->x, local_point->x), -ext->x);
    local_point->y = MaxF(MinF(ext->y, local_point->y), -ext->y);
    local_point->z = MaxF(MinF(ext->z, local_point->z), -ext->z);
}

// collide_explicit_sphere_box: sphere p (centre c, radius r) against box q (half extents at 0x24). The closest
// box point gives the compression; a sphere centre already inside the box ("delta_length" ~ 0) is treated as
// tunneling and pushed back along the box body's velocity when it moves fast enough.
int collide_explicit_sphere_box(CollShape* shape, BoxShape* box, const RVec3* sphere_center, u32 debug, f32 sphere_radius) {
    RMtx f = *(RMtx*)box->vf50();
    const RVec3* ext = &box->half;
    RVec3 local_point;
    RVec3 contact_point;
    RVec3 d;
    {
        local_point.x = sphere_center->x - f.pos.x;
        local_point.y = sphere_center->y - f.pos.y;
        local_point.z = sphere_center->z - f.pos.z;
        f32 x = Dot3(local_point.x, f.rot.x.x, local_point.y, f.rot.x.y, local_point.z, f.rot.x.z);
        f32 y = Dot3(local_point.x, f.rot.y.x, local_point.y, f.rot.y.y, local_point.z, f.rot.y.z);
        f32 z = Dot3(local_point.x, f.rot.z.x, local_point.y, f.rot.z.y, local_point.z, f.rot.z.z);
        local_point.x = x;
        local_point.y = y;
        local_point.z = z;
    }
    if (debug) {
        DebugPrint("cesb: cp1: %f, %f, %f R:(%f, %f, %f)", local_point.x, local_point.y, local_point.z, LoadF(&ext->x), LoadF(&ext->y), LoadF(&ext->z));
    }
    ClampToBox(&local_point, ext);
    MulVecM(&contact_point, &local_point, &f.rot);
    contact_point.x = contact_point.x + f.pos.x;
    contact_point.y = contact_point.y + f.pos.y;
    contact_point.z = contact_point.z + f.pos.z;
    d.x = contact_point.x - sphere_center->x;
    d.y = contact_point.y - sphere_center->y;
    d.z = contact_point.z - sphere_center->z;
    f32 len = sqrt(PSVECDotProduct(&d, &d));
    sphere_radius = 0.2f + (-len + sphere_radius);
    if (len < 0.01f) {
        if (debug) {
            DebugPrint("-collide_explicit_sphere_box: delta_length = %f", len);
        }
        RigidBody* rb = (RigidBody*)box->owner;
        if (rb) {
            TScale(&d, &((RigidBody*)rb)->vel, -1.0f);
            len = PSVECMag(&d);
            if (debug) {
                DebugPrint("tunneling: %1.2f", len);
            }
            if (len < Mph(10.0f)) {
                if (debug) {
                    DebugPrint("too slow");
                }
                return 0;
            }
            sphere_radius = In(10.0f);
            if (len < 0.01f) {
                return 0;
            }
        } else if (rb) {
            GamePanic("volume: explicit_sphere_box method: code should never get here");
            RVec3 v;
            rb->VelAt(&v, sphere_center);
            MulAdd(&contact_point.x, &sphere_center->x, &v.x, 1.5f * 0.016683351f);
            {
                local_point.x = contact_point.x - f.pos.x;
                local_point.y = contact_point.y - f.pos.y;
                local_point.z = contact_point.z - f.pos.z;
                f32 x = Dot3(local_point.x, f.rot.x.x, local_point.y, f.rot.x.y, local_point.z, f.rot.x.z);
                f32 y = Dot3(local_point.x, f.rot.y.x, local_point.y, f.rot.y.y, local_point.z, f.rot.y.z);
                f32 z = Dot3(local_point.x, f.rot.z.x, local_point.y, f.rot.z.y, local_point.z, f.rot.z.z);
                local_point.x = x;
                local_point.y = y;
                local_point.z = z;
            }
            if (debug) {
                DebugPrint("cesb: cp1: %f, %f, %f R:(%f, %f, %f)", local_point.x, local_point.y, local_point.z, LoadF(&ext->x), LoadF(&ext->y), LoadF(&ext->z));
            }
            ClampToBox(&local_point, ext);
            RVec3 back;
            MulVecM(&back, &local_point, &f.rot);
            back.x = back.x + f.pos.x;
            back.y = back.y + f.pos.y;
            back.z = back.z + f.pos.z;
            if (debug) {
                DebugPrint("backing up to %f, %f, %f", back.x, back.y, back.z);
            }
            d.x = back.x - sphere_center->x;
            d.y = back.y - sphere_center->y;
            d.z = back.z - sphere_center->z;
            len = PSVECMag(&d);
            if (len < 0.01f) {
                if (debug) {
                    DebugPrint("-collide_explicit_sphere_box: (2) delta_length = %f", len);
                }
                return 0;
            }
            sphere_radius = In(10.0f);
        } else {
            return 0;
        }
    }
    if (sphere_radius > 0.0f) {
        RVec3 n;
        f32 k = -1.0f / len;
        n.x = d.x * k;
        n.y = d.y * k;
        n.z = d.z * k;
        if (debug) {
            DebugPrint("colliding! cylinder_box(%p, %p: %d)", shape, box, shape->surface);
            RMtx* pf = shape->frame;
            DebugPrint("%f,%f,%f", pf->pos.x, pf->pos.y, pf->pos.z);
            DebugPrint("comp = %f!", sphere_radius);
        }
        DispatchSphereContact(shape, box, &contact_point, &n, 0, 0, sphere_radius, 0.0f, 0.0f);
        if (debug) {
            DebugPrint("-collide_explicit_sphere_box: COLLIDE!");
        }
        return 1;
    }
    if (debug) {
        DebugPrint("-collide_explicit_sphere_box: MISS (compression = %f)", sphere_radius);
    }
    return 0;
}

u32 BoxShape::vf50(void) {
    return (u32)this->frame; }

f32 gCarOnCarFriction = 0.8f;           // 0.8, car-on-car friction

// Sphere p against box q (half extents 0x24..0x2C, bounding radius 0x30, end-cap flags at 0x34), the box
// optionally offset by `off` in its own frame. Clamps the sphere centre into the box (`dir`, a direction in box
// space, keeps the x face open when moving away from it); a centre fully inside is backed out along the
// relative velocity. Cars touching cars scrape with a friction scaled by how aligned they are.
static inline void Clip(f32* v, f32 extent, u32* inside_mask, u32 bit) {
    if (*v > extent) {
        *v = extent;
    } else if (*v < -extent) {
        *v = -extent;
    } else {
        *inside_mask |= bit;
    }
}

// A tenth of a frame, as a one-element const array defined here: CollideSphereWithBox loads it like a global (velocity first,
// then the constant), and it sits at this spot of .sdata2 in retail. Name and array form unproven.
static const f32 kTenthStep[1] = {0.1f * 0.016683351f};
// In-place rotation shared by box and ring sphere collision tests.
static inline void RotatePointInPlace(RVec3* v, const RMtx* m) {
    f32 x = Dot3(v->x, m->rot.x.x, v->y, m->rot.x.y, v->z, m->rot.x.z);
    f32 y = Dot3(v->x, m->rot.y.x, v->y, m->rot.y.y, v->z, m->rot.y.z);
    f32 z = Dot3(v->x, m->rot.z.x, v->y, m->rot.z.y, v->z, m->rot.z.z);
    v->x = x;
    v->y = y;
    v->z = z;
}

int CollideSphereWithBox(SphereShape* sphere, BoxShape* box, const RVec3* off, const RVec3* dir) {
    RMtx f;
    RVec3 w;
    RVec3 contact_point;
    RVec3 local_point;
    RVec3 c;
    RVec3 sphere_velocity;
    RVec3 box_velocity;
    RVec3 relative_velocity;
    RVec3 back;
    RVec3 dd;
    RVec3 d;
    RVec3 n;
    RVec3 o;
    f32 d2;
    // Declaration order sets the FPR numbering: comp, fp, fq after t, fr, k (comp f31, fp f30, fq f29).
    f32 t;
    f32 fr;
    f32 k;
    f32 comp;
    f32 fp;
    f32 fq;
    if (!off) {
        const Vec* qpos = (const Vec*)(box->vf50() + 0x24);
        d2 = PSVECSquareDistance(&sphere->world_center, qpos);
    } else {
        RMtx* m = (RMtx*)box->vf50();
        MulVecM(&w, off, &m->rot);
        w.x = w.x + m->pos.x;
        w.y = w.y + m->pos.y;
        w.z = w.z + m->pos.z;
        d2 = PSVECSquareDistance(&sphere->world_center, &w);
    }
    f32 rr = LoadF(&box->radius) + LoadF(&sphere->radius);
    if (d2 > rr * rr) {
        return 0;
    }
    f = *(RMtx*)box->vf50();
    if (off) {
        MulVecM(&o, off, &f.rot);
        f.pos.x = f.pos.x + o.x;
        f.pos.y = f.pos.y + o.y;
        f.pos.z = f.pos.z + o.z;
    }
    RigidBody* pb = (RigidBody*)sphere->owner;
    RigidBody* qb = (RigidBody*)box->owner;
    u32 caps;
    u32 in = 0;
    c.x = sphere->world_center.x;
    c.y = sphere->world_center.y;
    c.z = sphere->world_center.z;
    local_point.x = c.x - f.pos.x;
    local_point.y = c.y - f.pos.y;
    local_point.z = c.z - f.pos.z;
    RotatePointInPlace(&local_point, &f);
    if (!dir || local_point.x * dir->x > 0.0f || (f32)__fabs(dir->y) > LoadF(&box->half.y)) {
        f32* localX = &local_point.x;
        Clip(localX, box->half.x, &in, 1);
    }
    Clip(&local_point.y, box->half.y, &in, 2);
    caps = box->linked_ends;
    if ((caps & 1) && local_point.z > LoadF(&box->half.z)) {
        return 0;
    }
    if ((caps & 2) && local_point.z < -box->half.z) {
        return 0;
    }
    Clip(&local_point.z, box->half.z, &in, 4);
    if (in == 7) {
        if (pb) {
            pb->VelAt(&sphere_velocity, &c);
        } else {
            sphere_velocity.x = 0.0f;
            sphere_velocity.y = 0.0f;
            sphere_velocity.z = 0.0f;
        }
        if (qb) {
            qb->VelAt(&box_velocity, &c);
        } else {
            box_velocity.x = 0.0f;
            box_velocity.y = 0.0f;
            box_velocity.z = 0.0f;
        }
        relative_velocity.x = sphere_velocity.x - box_velocity.x;
        relative_velocity.y = sphere_velocity.y - box_velocity.y;
        relative_velocity.z = sphere_velocity.z - box_velocity.z;
        back.x = c.x + relative_velocity.x * kTenthStep[0];
        back.y = c.y + relative_velocity.y * kTenthStep[0];
        back.z = c.z + relative_velocity.z * kTenthStep[0];
        dd.x = f.pos.x - c.x;
        dd.y = f.pos.y - c.y;
        dd.z = f.pos.z - c.z;
        if (PSVECDotProduct(&dd, &relative_velocity) > 0.001f) {
            ToBoxSpace(&local_point, &back, &f);
        }
    }
    MulVecM(&contact_point, &local_point, &f.rot);
    contact_point.x = contact_point.x + f.pos.x;
    contact_point.y = contact_point.y + f.pos.y;
    contact_point.z = contact_point.z + f.pos.z;
    d.x = contact_point.x - c.x;
    d.y = contact_point.y - c.y;
    d.z = contact_point.z - c.z;
    f32 len = sqrt(PSVECDotProduct(&d, &d));
    if (len < 0.05f) {
        return 0;
    }
    comp = 0.2f + (-len + LoadF(&sphere->radius));
    fq = 0.0f;
    if (comp > fq) {
        fp = fq;
        k = -1.0f / len;
        n.x = d.x * k;
        n.y = d.y * k;
        n.z = d.z * k;
        if (qb && pb) {
            u32 qf = box->x1C;
            u32 pf = sphere->x1C;
            u32 mask = ((~(qf ^ pf) >> 2 & 1) ? 2 : 0) | 1;
            bool qa = (qf & mask) != 0;
            bool pa = (pf & mask) != 0;
            if ((qa && IsCarObj((u8*)pb)) || (pa && IsCarObj((u8*)qb))) {
                fr = gCarOnCarFriction;
                t = 2.8f * (PSVECDotProduct(&pb->mtx.rot.z, &qb->mtx.rot.z) - 0.5f);
                fr *= MaxF(MinF(1.0f, t), 0.0f);
                if (pa) {
                    fp = fr;
                }
                if (qa) {
                    fq = fr;
                }
            }
        }
        if (pb) {
            DispatchSphereContact(sphere, box, &contact_point, &n, 0, 0, comp, fp, fq);
        } else {
            TScale(&n, &n, -1.0f);
            DispatchSphereContact(box, sphere, &contact_point, &n, 0, 0, comp, fq, fp);
        }
        return 1;
    }
    return 0;
}

// Sphere p against ring q (major radius 0x24, tube radius 0x28): in ring space, within the slab, the
// nearest point of the ring's centre circle gives the contact.
int CollideSphereRing(SphereShape* sphere, RingVol* ring) {
    RVec3 local_center;
    RVec3 a;
    RVec3 n;
    RVec3 w;
    RVec3 world_normal;
    RMtx* f = ring->frame;
    local_center.x = sphere->world_center.x - f->pos.x;
    local_center.y = sphere->world_center.y - f->pos.y;
    local_center.z = sphere->world_center.z - f->pos.z;
    RotatePointInPlace(&local_center, f);
    f32 sphere_radius = sphere->radius;
    f32 R = ring->inner;
    f32 ring_radius = ring->ring;
    if (local_center.z < sphere_radius + ring_radius && local_center.z > -(sphere_radius + ring_radius)) {
        f32 dist = (f32)sqrt(Sq(local_center.x) + Sq(local_center.y));
        f32 pen = (sphere_radius + ring_radius) - FAbs(dist - R);
        if (pen > 0.0f) {
            if (dist > R + ring_radius) {
                f32 k = (dist - sphere_radius) / dist;
                a.x = local_center.x * k;
                a.y = local_center.y * k;
                a.z = local_center.z * k;
            } else if (dist < R - ring_radius) {
                f32 k = (dist + sphere_radius) / dist;
                a.x = local_center.x * k;
                a.y = local_center.y * k;
                a.z = local_center.z * k;
            } else {
                a = local_center;
            }
            a.z = 0.0f;
            n.x = local_center.x - a.x;
            n.y = local_center.y - a.y;
            n.z = local_center.z - a.z;
            PSVECNormalize(&n, &n);
            a.z = local_center.z;
            RMtx* m = ring->frame;
            MulVecM(&w, &a, &m->rot);
            w.x += m->pos.x;
            w.y += m->pos.y;
            w.z += m->pos.z;
            MulVecM(&world_normal, &n, &ring->frame->rot);
            DispatchSphereContact(sphere, ring, &w, &world_normal, 0, 0, pen, 0.0f, 0.0f);
            return 1;
        }
    }
    return 0;
}

// Capsule (q: frame at 0xC with axis at 0x18 and centre at 0x24, half length 0x28, radius 0x24):
// the cylinder test, then a sphere test at each end.

int CollideSphereCapsule(CollShape* shape, u8* sphere_center, TubeShape* tube, f32 sphere_radius) {
    if (CollideSphereTubeSide(shape, (f32*)sphere_center, tube, sphere_radius)) {
        return 1;
    }
    TubeShape* t = (TubeShape*)tube;
    RMtx* m = t->frame;
    f32 h = LoadF(&t->half);
    RVec3 a;
    RVec3 b;
    RVec3 axis = m->rot.z;
    RVec3 org = m->pos;
    f32 rad = LoadF(&t->rad);
    MulAdd(&a.x, &org.x, &axis.x, h);
    MulAdd(&b.x, &org.x, &axis.x, -h);
    bool hit = false;
    hit |= CollideSpheresAt(shape, (f32*)sphere_center, tube, &a.x, 0, 0, sphere_radius, rad);
    hit |= CollideSpheresAt(shape, (f32*)sphere_center, tube, &b.x, 0, 0, sphere_radius, rad);
    return hit;
}

void SphereCollideTube(u8* sphere, u32 tube) { CollideSphereCapsule((CollShape*)sphere, (u8*)&((SphereShape*)sphere)->world_center.x, (TubeShape*)tube, ((SphereShape*)sphere)->radius); }


// Sets flat sphere q's radius from how edge-on it is to sphere p, then collides them.
void CollideSphereFlatSphere(SphereShape* sphere, FlatSphereShape* flat_sphere) {
    RVec3* c = &sphere->world_center;
    RVec3 d;
    d.x = c->x - flat_sphere->world_center.x;
    d.y = c->y - flat_sphere->world_center.y;
    d.z = c->z - flat_sphere->world_center.z;
    f32 distance_squared = PSVECSquareDistance(c, &flat_sphere->world_center);
    f32 r;
    if (distance_squared > 0.1f) {
        f32 inv = 1.0f / (f32)sqrt(distance_squared);
        d.x *= inv;
        d.y *= inv;
        d.z *= inv;
        f32 k = (f32)__fabs(PSVECDotProduct(&d, &flat_sphere->frame->rot.y));
        r = flat_sphere->across + k * (flat_sphere->along - flat_sphere->across);
    } else {
        f32 b = flat_sphere->along;
        f32 a = flat_sphere->across;
        r = a > b ? a : b;
    }
    flat_sphere->radius = r;
    CollideSphereSphere(sphere, flat_sphere, 0, 0);
}


// Sets flat sphere q's radius from how edge-on it is to p, then collides them.
void CollideTubeFlatSphere(TubeShape* tube, FlatSphereShape* flat_sphere) {
    RMtx* f = tube->frame;
    RVec3 d;
    d.x = f->pos.x - flat_sphere->world_center.x;
    d.y = f->pos.y - flat_sphere->world_center.y;
    d.z = f->pos.z - flat_sphere->world_center.z;
    f32 distance_squared = PSVECSquareDistance(&f->pos, &flat_sphere->world_center);
    f32 r;
    if (distance_squared > 0.1f) {
        f32 inv = 1.0f / (f32)sqrt(distance_squared);
        d.x *= inv;
        d.y *= inv;
        d.z *= inv;
        f32 c = (f32)__fabs(PSVECDotProduct(&d, &flat_sphere->frame->rot.y));
        r = flat_sphere->across + c * (flat_sphere->along - flat_sphere->across);
    } else {
        f32 b = flat_sphere->along;
        f32 a = flat_sphere->across;
        r = a > b ? a : b;
    }
    flat_sphere->radius = r;
    SphereCollideTube((u8*)flat_sphere, (u32)tube);
}

RVec3 GetShapePosition(BoxShape* box);

// Sets flat sphere p's radius from how edge-on it is to box q, then collides them.
void CollideFlatSphereBox(FlatSphereShape* flat_sphere, BoxShape* box, const RVec3* off, const RVec3* dir) {
    RVec3 c = GetShapePosition(box);
    RVec3 d;
    d.x = c.x - flat_sphere->world_center.x;
    d.y = c.y - flat_sphere->world_center.y;
    d.z = c.z - flat_sphere->world_center.z;
    f32 distance_squared = PSVECSquareDistance(&c, &flat_sphere->world_center);
    f32 r;
    if (distance_squared > 0.1f) {
        f32 inv = 1.0f / (f32)sqrt(distance_squared);
        d.x *= inv;
        d.y *= inv;
        d.z *= inv;
        f32 k = (f32)__fabs(PSVECDotProduct(&d, &flat_sphere->frame->rot.y));
        r = flat_sphere->across + k * (flat_sphere->along - flat_sphere->across);
    } else {
        f32 hi = flat_sphere->along;
        f32 lo = flat_sphere->across;
        r = lo > hi ? lo : hi;
    }
    flat_sphere->radius = r;
    CollideSphereWithBox(flat_sphere, box, off, dir);
}

// Flat sphere s takes a radius between its min (0x54) and max (0x58) by how edge-on it is to c.
static inline void FlatRadius(FlatSphereShape* flat_sphere, const RVec3* contact_point) {
    const RVec3* c = contact_point;
    RVec3 d;
    f32 r;
    d.x = c->x - flat_sphere->world_center.x;
    d.y = c->y - flat_sphere->world_center.y;
    d.z = c->z - flat_sphere->world_center.z;
    f32 distance_squared = PSVECSquareDistance(c, &flat_sphere->world_center);
    if (distance_squared > 0.1f) {
        f32 inv = 1.0f / (f32)sqrt(distance_squared);
        d.x *= inv;
        d.y *= inv;
        d.z *= inv;
        f32 k = (f32)__fabs(PSVECDotProduct(&d, &flat_sphere->frame->rot.y));
        r = flat_sphere->across + k * (flat_sphere->along - flat_sphere->across);
    } else {
        f32 hi = flat_sphere->along;
        f32 lo = flat_sphere->across;
        r = lo > hi ? lo : hi;
    }
    flat_sphere->radius = r;
}

// Sets both flat spheres' radii from how edge-on they are to each other, then collides them.
void CollideFlatSpheres(FlatSphereShape* flat_sphere, FlatSphereShape* other_flat_sphere) {
    FlatRadius(flat_sphere, &other_flat_sphere->world_center);
    FlatRadius(other_flat_sphere, &flat_sphere->world_center);
    CollideSphereSphere(flat_sphere, other_flat_sphere, 0, 0);
}

// Sets flat sphere p's radius from how edge-on it is to ring q, then collides them.
void CollideFlatSphereRing(FlatSphereShape* flat_sphere, RingVol* ring) {
    RVec3* c = &ring->frame->pos;
    RVec3 d;
    d.x = c->x - flat_sphere->world_center.x;
    d.y = c->y - flat_sphere->world_center.y;
    d.z = c->z - flat_sphere->world_center.z;
    f32 distance_squared = PSVECSquareDistance(c, &flat_sphere->world_center);
    f32 r;
    if (distance_squared > 0.1f) {
        f32 inv = 1.0f / (f32)sqrt(distance_squared);
        d.x *= inv;
        d.y *= inv;
        d.z *= inv;
        f32 k = (f32)__fabs(PSVECDotProduct(&d, &flat_sphere->frame->rot.y));
        r = flat_sphere->across + k * (flat_sphere->along - flat_sphere->across);
    } else {
        f32 b = flat_sphere->along;
        f32 a = flat_sphere->across;
        r = a > b ? a : b;
    }
    flat_sphere->radius = r;
    CollideSphereRing(flat_sphere, ring);
}


static inline f32 Det33(f32 m[3][3]) {
    return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) + m[0][1] * (m[1][2] * m[2][0] - m[1][0] * m[2][2]) +
           m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
}

// Closest approach of the lines p0 + t*d0 and p1 + s*d1; 0 when they are parallel.
int ClosestApproachOfLines(const f32* p0, const f32* d0, const f32* p1, const f32* d1, f32* t, f32* s) {
    f32 m[3][3];
    PVec3A w;
    PVec3A n;
    w.v[0] = p1[0] - p0[0];
    w.v[1] = p1[1] - p0[1];
    w.v[2] = p1[2] - p0[2];
    PSVECCrossProduct((const Vec*)d0, (const Vec*)d1, (Vec*)n.v);
    f32 nn = PSVECDotProduct((const Vec*)n.v, (const Vec*)n.v);
    if (nn > 0.001f * 0.001f) {
        m[0][0] = w.v[0];
        m[0][1] = d1[0];
        m[0][2] = n.v[0];
        m[1][0] = w.v[1];
        m[1][1] = d1[1];
        m[1][2] = n.v[1];
        m[2][0] = w.v[2];
        m[2][1] = d1[2];
        m[2][2] = n.v[2];
        *t = Det33(m) / nn;
        m[0][1] = d0[0];
        m[1][1] = d0[1];
        m[2][1] = d0[2];
        *s = Det33(m) / nn;
        return 1;
    }
    return 0;
}


// Tube p against tube q: closest points of the two axes (parameters clamped to the half lengths when
// `clamp`, else out-of-range is a miss); overlapping radii report one contact at the midpoint.

// Helper name unproven.
static inline RVec3 Midpoint(const RVec3& a, const RVec3& b) {
    RVec3 r;
    r.x = a.x + b.x;
    r.y = a.y + b.y;
    r.z = a.z + b.z;
    r.x /= 2.0f;
    r.y /= 2.0f;
    r.z /= 2.0f;
    return r;
}

int CollideTubes(TubeShape* tube, TubeShape* other_tube, int clamp, CollShape* who) {
    f32 m[3][3];
    RVec3 ca;
    RVec3 cb;
    RVec3 pa;
    RVec3 pb;
    RVec3 da;
    RVec3 db;
    RVec3 d;
    RVec3 n;
    RVec3 mid;
    RVec3 w;
    RVec3 diff;
    f32 s;
    f32 t;
    ca = tube->frame->pos;
    cb = other_tube->frame->pos;
    da = tube->frame->rot.z;
    db = other_tube->frame->rot.z;
    d.x = cb.x - ca.x;
    d.y = cb.y - ca.y;
    d.z = cb.z - ca.z;
    PSVECCrossProduct(&da, &db, &n);
    f32 nn = PSVECDotProduct(&n, &n);
    f32 la = tube->half;
    f32 lb = other_tube->half;
    if (nn < 0.1f) {
        mid.x = ca.x + cb.x;
        mid.y = ca.y + cb.y;
        mid.z = ca.z + cb.z;
        mid.x /= 2.0f;
        mid.y /= 2.0f;
        mid.z /= 2.0f;
        w.x = mid.x - ca.x;
        w.y = mid.y - ca.y;
        w.z = mid.z - ca.z;
        s = PSVECDotProduct(&da, &w);
        w.x = mid.x - cb.x;
        w.y = mid.y - cb.y;
        w.z = mid.z - cb.z;
        t = PSVECDotProduct(&db, &w);
    } else {
        if (!((f32)__fabs(nn) <= __float_epsilon[0])) {
        m[0][0] = d.x;
        m[0][1] = db.x;
        m[0][2] = n.x;
        m[1][0] = d.y;
        m[1][1] = db.y;
        m[1][2] = n.y;
        m[2][0] = d.z;
        m[2][1] = db.z;
        m[2][2] = n.z;
        s = Det33(m) / nn;
        m[0][1] = da.x;
        m[1][1] = da.y;
        m[2][1] = da.z;
        t = Det33(m) / nn;
        } else {
            return 0;
        }
    }
    if (!clamp) {
        if (s < -la || s > la || t < -lb || t > lb) {
            return 0;
        }
    } else {
        if (s < -la) {
            s = -la;
        }
        if (s > la) {
            s = la;
        }
        if (t < -lb) {
            t = -lb;
        }
        if (t > lb) {
            t = lb;
        }
    }
    MulAdd(&pa.x, &ca.x, &da.x, s);
    MulAdd(&pb.x, &cb.x, &db.x, t);
    diff.x = pb.x - pa.x;
    diff.y = pb.y - pa.y;
    diff.z = pb.z - pa.z;
    f32 dist = PSVECMag(&diff);
    if ((f32)__fabs(dist) <= __float_epsilon[0]) {
        return 0;
    }
    f32 rb = other_tube->rad;
    f32 ra = tube->rad;
    f32 pen = ra + rb - dist;
    if (pen < 0.0f) {
        return 0;
    }
    RVec3 at = Midpoint(pa, pb);
    RVec3 nrm;
    TScale(&nrm, &diff, -1.0f / dist);
    DispatchSphereContact(who ? who : tube, other_tube, (const RVec3*)&at.x, &nrm, 0, 0, pen, 0.0f, 0.0f);
    return 1;
}

// Tube p vs q: the cylinder first, then both end caps as spheres.
int CollideTubeAndCaps(TubeShape* tube, TubeShape* other_tube) {
    bool hit = false;
    hit |= CollideTubes(tube, other_tube, 0, 0);
    if (hit) {
        return 1;
    }
    RMtx* m = tube->frame;
    f32 h = LoadF(&tube->half);
    RVec3 a;
    RVec3 b;
    RVec3 dir = m->rot.z;
    RVec3 mid = m->pos;
    f32 r = LoadF(&tube->rad);
    MulAdd(&a.x, &mid.x, &dir.x, h);
    MulAdd(&b.x, &mid.x, &dir.x, -h);
    hit |= CollideSphereTubeSide(tube, &a.x, other_tube, r);
    hit |= CollideSphereTubeSide(tube, &b.x, other_tube, r);
    return hit;
}

// Capsule p against capsule q: bounding spheres, then the axis segments, then p's end spheres.
int CollideCapsuleCapsule(TubeShape* tube, TubeShape* other_tube) {
    RMtx* fq = other_tube->frame;
    RMtx* fp = tube->frame;
    RVec3 d;
    d.x = fp->pos.x - fq->pos.x;
    d.y = fp->pos.y - fq->pos.y;
    d.z = fp->pos.z - fq->pos.z;
    f32 rq = other_tube->Radius();
    f32 rp = tube->Radius();
    f32 r = rp + rq;
    f32 r2 = r * r;
    if (PSVECDotProduct(&d, &d) < r2) {
        bool hit = false;
        hit |= CollideTubeAndCaps(tube, other_tube);
        if (hit) {
            return 1;
        }
        RMtx* m = tube->frame;
        f32 h = LoadF(&tube->half);
        RVec3 a;
        RVec3 b;
        RVec3 axis = m->rot.z;
        RVec3 org = m->pos;
        f32 rad = LoadF(&tube->rad);
        MulAdd(&a.x, &org.x, &axis.x, h);
        MulAdd(&b.x, &org.x, &axis.x, -h);
        hit |= CollideSphereCapsule(tube, (u8*)&a, other_tube, rad);
        if (hit) {
            return 1;
        }
        hit |= CollideSphereCapsule(tube, (u8*)&b, other_tube, rad);
        return hit;
    }
    return 0;
}

f32 TubeBase::Radius(void) {
    return this->rad + this->half; }


// Ray from + t*dir against the sphere (c, r): the nearer hit if it lies in [0, *t), with its normal.
int IntersectRaySphere(const f32* from, const f32* dir, f32* t, f32* normal, const f32* sphere_center, f32 sphere_radius) {
    PVec3A m;
    m.v[0] = from[0] - sphere_center[0];
    m.v[1] = from[1] - sphere_center[1];
    m.v[2] = from[2] - sphere_center[2];
    f32 b = 2.0f * PSVECDotProduct((const Vec*)m.v, (const Vec*)dir);
    f32 mm = PSVECDotProduct((const Vec*)m.v, (const Vec*)m.v);
    f32 disc = b * b - 4.0f * (mm - sphere_radius * sphere_radius);
    if (disc > 1e-5f) {
        f32 t0 = 0.5f * (-b - (f32)sqrt(disc));
        if (t0 >= 0.0f && t0 < *t) {
            *t = t0;
            normal[0] = m.v[0] + dir[0] * t0;
            normal[1] = m.v[1] + dir[1] * t0;
            normal[2] = m.v[2] + dir[2] * t0;
            f32 len = PSVECMag((const Vec*)normal);
            f32 k = 0.0001f;
            f32 inv = 1.0f / (k > len ? k : len);
            normal[0] *= inv;
            normal[1] *= inv;
            normal[2] *= inv;
            return 1;
        }
    }
    return 0;
}

// Impulse magnitude for a contact at `at` with normal n on a body (centre of mass com, inverse inertia
// iinv, mass, restitution e) moving at v: -(1 + e) v.n / (1/mass + n.((iinv (r x n)) x r)), capped.
f32 CalculateContactImpulse(const u8* com, const RVec3* contact_velocity, const u8* iinv, const RVec3* contact_point, const f32* normal, f32 mass, f32 restitution) {
    RVec3 vel;
    PVec3A r;
    PVec3A nn;
    PVec3A un;
    RVec3 rn;
    RVec3 t;
    PVec3A u;
    f32 rx = contact_point->x - ((RVec3*)com)->x;
    f32 ry = contact_point->y - ((RVec3*)com)->y;
    f32 rz = contact_point->z - ((RVec3*)com)->z;
    f32 vz, vy, vx;
    vx = contact_velocity->x;
    vy = contact_velocity->y;
    vz = contact_velocity->z;
    vel.x = vx;
    vel.y = vy;
    vel.z = vz;
    r.v[0] = rx;
    r.v[1] = ry;
    r.v[2] = rz;
    nn = *(const PVec3A*)normal;
    if (PSVECDotProduct(&vel, (const Vec*)normal) < 0.0f) {
        un = nn;
        PSVECNormalize((const Vec*)un.v, (Vec*)un.v);
        PSVECCrossProduct((const Vec*)r.v, (const Vec*)un.v, &rn);
        MulVecM(&t, &rn, &((const RMtx*)iinv)->rot);
        PSVECCrossProduct(&t, (const Vec*)r.v, (Vec*)u.v);
        f32 denom = 1.0f / mass + PSVECDotProduct((const Vec*)un.v, (const Vec*)u.v);
        if ((f32)__fabs(denom) > 1e-7f) {
            f32 j = (-(1.0f + restitution) * PSVECDotProduct(&vel, (const Vec*)un.v)) / denom;
            f32 cap = 100000.0f;
            cap = cap < j ? cap : j;
            return cap;
        }
    }
    return 0.0f;
}

extern f32 __float_epsilon[];       // FLT_EPSILON

// Clips the ray parameter range [*tmin, *tmax] against the slab |o + t*d| <= r.
int ClipRayToSlab(f32* tmin, f32* tmax, f32 origin, f32 direction, f32 half_extent) {
    if ((f32)__fabs(direction) <= __float_epsilon[0]) {
        if (origin < -half_extent || origin > half_extent) {
            return 0;
        }
        return 1;
    }
    f32 t2 = (-half_extent - origin) / direction;
    f32 t1 = (half_extent - origin) / direction;
    f32 lo = t2 < t1 ? t2 : t1;
    *tmin = *tmin > lo ? *tmin : lo;
    f32 hi = t2 > t1 ? t2 : t1;
    *tmax = *tmax < hi ? *tmax : hi;
    if (*tmin > *tmax) {
        return 0;
    }
    return !(*tmax < 0.0f);
}

// out = rotation^T * in (into the frame's space).

// Ray from + t*dir against the box (frame m, half sizes hx, hy, hz): slab test in box space; the entry
// distance replaces *t when nearer.
int IntersectRayBox(const RVec3* from, const RVec3* dir, f32* t, const RMtx* m, f32 half_x, f32 half_y, f32 half_z) {
    RVec3 local_origin;
    RVec3 local_direction;
    f32 tmin;
    f32 tmax;
    local_origin.x = from->x - m->pos.x;
    local_origin.y = from->y - m->pos.y;
    local_origin.z = from->z - m->pos.z;
    {
        f32 x = Dot3(local_origin.x, m->rot.x.x, local_origin.y, m->rot.x.y, local_origin.z, m->rot.x.z);
        f32 y = Dot3(local_origin.x, m->rot.y.x, local_origin.y, m->rot.y.y, local_origin.z, m->rot.y.z);
        f32 z = Dot3(local_origin.x, m->rot.z.x, local_origin.y, m->rot.z.y, local_origin.z, m->rot.z.z);
        local_origin.x = x;
        local_origin.y = y;
        local_origin.z = z;
    }
    MulVecT(&local_direction, dir, &m->rot);
    tmin = -1e8f;
    tmax = 1e8f;
    if (ClipRayToSlab(&tmin, &tmax, local_origin.x, local_direction.x, half_x) && ClipRayToSlab(&tmin, &tmax, local_origin.y, local_direction.y, half_y) &&
        ClipRayToSlab(&tmin, &tmax, local_origin.z, local_direction.z, half_z) && tmin < *t) {
        *t = tmin;
        return 1;
    }
    return 0;
}

// One box half-axis: direction and extent.
struct BoxAxis {
    PlainRVec3 dir;
    f32 ext;
};

// Frame of one box edge: the two cross axes, the edge axis and the edge centre.
struct EdgeFrame {
    RVec3 a;
    RVec3 b;
    RVec3 axis;
    RVec3 pos;
};

u8 gBoxEdgeTube[0x30];  // scratch tube volume for box edges

// p against box q's edges: the four edges along each of q's x and z axes are tested as tubes of
// radius 0.75 inset by that radius.
}
extern "C" {

// Axis lookup shared by the edge direction and its two neighbouring half axes.
static inline BoxAxis& BoxHalfAxisAt(BoxAxis* axes, u32 index) { return axes[index]; }

int CollideTubeBoxEdges(TubeShape* tube, BoxShape* box) {
    TubeShape* t;
    RMtx fr = *(RMtx*)box->vf50();
    const f32 halfX = box->half.x;
    const f32 halfY = box->half.y;
    const f32 halfZ = box->half.z;
    bool hit = false;
    BoxAxis ax[3] = {{fr.rot.x, halfX}, {fr.rot.y, halfY}, {fr.rot.z, halfZ}};
    int i;
    for (i = 0; i < 3; i++) {
        if (i == 1) {
            continue;
        }
        EdgeFrame e;
        BoxAxis* aa = &BoxHalfAxisAt(ax, (i + 1) % 3);
        BoxAxis* ab = &BoxHalfAxisAt(ax, (i + 2) % 3);
        int j;
        BoxAxis& ai = BoxHalfAxisAt(ax, i);
        e.axis.x = ai.dir.x;
        e.axis.y = ai.dir.y;
        e.axis.z = ai.dir.z;
        e.a.x = aa->dir.x;
        e.a.y = aa->dir.y;
        e.a.z = aa->dir.z;
        e.b.x = ab->dir.x;
        e.b.y = ab->dir.y;
        e.b.z = ab->dir.z;
        for (j = 0; j < 4; j++) {
            e.pos = fr.pos;
            f32 k = (aa->ext - 0.75f) * ((j & 1) ? -1.0f : 1.0f);
            e.pos.x += aa->dir.x * k;
            e.pos.y += aa->dir.y * k;
            e.pos.z += aa->dir.z * k;
            k = (ab->ext - 0.75f) * ((j & 2) ? -1.0f : 1.0f);
            e.pos.x += ab->dir.x * k;
            e.pos.y += ab->dir.y * k;
            e.pos.z += ab->dir.z * k;
            t = new (gBoxEdgeTube) TubeShape(box->owner, (const RMtx*)&e, LoadF(&box->stiff),
                                             LoadF(&box->skin), 0.75f, LoadF(&ai.ext));
            hit |= CollideTubes(t, tube, 1, box);
        }
    }
    return hit;
}

// Capsule p against q: the point of p's axis nearest q's centre (clamped to +-half length 0x28) is
// tested as a sphere of p's radius; types 0x73 / 0x74 take CollideTubeBoxEdges instead.
// Body type ids (0x20 of a body); the two values here take the edge-tube test.
enum SphBodyType { SPH_TYPE_73 = 0x73, SPH_TYPE_74 = 0x74 };

int CollideTubeWithBox(TubeShape* tube, BoxShape* box) {
    if ((SphBodyType)tube->surface == SPH_TYPE_73 || (SphBodyType)tube->surface == SPH_TYPE_74) {
        return CollideTubeBoxEdges(tube, box);
    }
    RMtx oq;
    RMtx fp;
    RVec3 c;
    RVec3 d;
    oq = *(RMtx*)box->vf50();
    fp = *tube->frame;
    c = fp.pos;
    d.x = c.x - oq.pos.x;
    d.y = c.y - oq.pos.y;
    d.z = c.z - oq.pos.z;
    f32 nh;
    f32 h = tube->half;
    nh = -h;
    f32 s = -PSVECDotProduct(&fp.rot.z, &d);
    f32 v = h < s ? h : s;
    v = v > nh ? v : nh;
    c.x = c.x + fp.rot.z.x * v;
    c.y = c.y + fp.rot.z.y * v;
    c.z = c.z + fp.rot.z.z * v;
    return collide_explicit_sphere_box(tube, box, &c, 0, tube->rad);
}

// Capsule p against q, with the centre offset kept for a debug view that is compiled out.
int CollideTubeBox(TubeShape* tube, BoxShape* box) {
    RMtx* fq = (RMtx*)box->vf50();
    RMtx* fp = tube->frame;
    f32 x = fp->pos.x - fq->pos.x;
    f32 y = fp->pos.y - fq->pos.y;
    f32 z = fp->pos.z - fq->pos.z;
    RVec3 d(x, y, z);
    bool hit = false;
    hit |= CollideTubeWithBox(tube, box);
    return hit;
}

void SwapQuadtreeNodeBytes(u8* tree, int i) {
#if !defined(__MWERKS__) && !defined(GAME_FILE_DATA_NEEDS_SWAP)
    return;  // PC: the little-endian quadtree is already native (see byteswap.h)
#endif
    u8* n = tree + i * 8;
    SwapHalf(n);
    SwapHalf(n + 2);
    SwapHalf(n + 4);
    SwapHalf(n + 6);
    if (*(u16*)(n + 4)) {
        for (int k = 0; k < 4; k++) {
            SwapQuadtreeNodeBytes(tree, *(u16*)(n + 4) + k);
        }
    }
}

void CollShape::vf1C(const RVec3* force, const RVec3* contact_point, int kind, void* c) {
    u8* o = (u8*)this->owner;
    if (o) {
        VE(o)->v48(force, contact_point, kind, c);
    }
}

void CollShape::Push(void* a, const RVec3* b, const RVec3* c, int d, const RVec3* e, void* f, f32 g) {
    if (owner) {
        ((RigidBody*)owner)->Push(this, a, b, c, d, e, f, g);
    } else if (data) {
        OnCarHitStaticObject(data, c, f, b);
    }
}

// Forwards an impulse notice (RigidBody::Push records the shape) to the owner's slot 0x4C, RigidBody::OnImpulse,
// with the same arguments (the call passes them through untouched in r4-r8).
void CollShape::OnImpulse(const RVec3* impulse, const RVec3* contact_point, int kind, void* c, void* by) {
    if (owner) {
        ((RigidBody*)owner)->OnImpulse(impulse, contact_point, kind, c, by);
    }
}

void CollShape::SetData(u8* q) {
    this->data = q;
    this->SetFrame((RMtx*)(q + 4));
}

void CollShape::SetFrame(RMtx* p_v) {
    this->frame = p_v; }

// Collision volume base constructor from file data (byte-swapped when `swap`).
CollShape::CollShape(u32 a, u32 swap) {
    if (swap) {
        SwapWord(&this->type);
        SwapWord(&this->stiff);
        SwapWord(&this->skin);
        SwapWord(&this->surface);
        SwapWord(&this->x1C);
    }
    this->data = (u8*)a;
    this->owner = 0;
    this->frame = (RMtx*)(a + 4);
}

// Sphere volume constructor from file data (byte-swapped when `swap`).
SphereShape::SphereShape(u32 a, u32 swap) : CollShape(a, swap) {
    if (swap) {
        SwapWord(&this->radius);
        f32* w = (f32*)&this->center;
        for (int i = 0; i < 3; i++) {
            SwapWord(&w[i]);
        }
        if (this->surface == 0x3EB) {
            this->radius += 3.35f;
        }
    }
    this->in_water = 0;
    this->world_center.x = 0.0f;
    this->world_center.y = 0.0f;
    this->world_center.z = 0.0f;
    this->f40.x = 0.0f;
    this->f40.y = 0.0f;
    this->f40.z = 0.0f;
    this->water_height = 0.0f;
}

void AddCollVolumeOffset(u8* owner, RVec3* position) {
    position->x += ((CollVolume*)owner)->offset.x;
    position->y += ((CollVolume*)owner)->offset.y;
    position->z += ((CollVolume*)owner)->offset.z;
}

// World centre = frame * local centre.
void SphereShape::UpdatePosition(void) {
    RMtx* f = frame;
    MulVecM(&world_center, &center, &f->rot);
    world_center.x = world_center.x + f->pos.x;
    world_center.y = world_center.y + f->pos.y;
    world_center.z = world_center.z + f->pos.z;
}

void SphereShape::Reset(void) {
    this->in_water = 0;
    this->f40.x = 0.0f;
    this->f40.y = 0.0f;
    this->f40.z = 0.0f;
    this->world_center.x = 0.0f;
    this->world_center.y = 0.0f;
    this->world_center.z = 0.0f;
}


// Collides sphere `p` against volume `o` by its type tag.
void SphereShape::Collide(u8* other) {
    switch (((CollShape*)other)->type) {
    case 'RAGD':
        break;
    case 'FLSR':
        CollideSphereFlatSphere(this, (FlatSphereShape*)other);
        break;
    case 'SPHR':
        CollideSphereSphere(this, (SphereShape*)other, 0, 0);
        break;
    case 'TUBE':
        SphereCollideTube((u8*)this, (u32)other);
        break;
    case 'BOX ':
        CollideSphereWithBox(this, (BoxShape*)other, 0, 0);
        break;
    case 'GRUP':
        ((CollShape*)other)->Collide((u8*)this);
        break;
    case 'RING':
        CollideSphereRing(this, (RingVol*)other);
        break;
    case 'POLY':
        ((CollShape*)other)->Collide((u8*)this);
        break;
    case 'PMSH':
        ((CollShape*)other)->Collide((u8*)this);
        break;
    default:
        GamePanic("Unsupported collision type: Sphere-%x", ((CollShape*)other)->type);
        break;
    }
}

void SphereShape::CollideGround(void) {
    ResolveSphereGroundCollision(this, &this->world_center.x, &this->f40.x, this->radius); }

int SphereShape::IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* normal) {
    return IntersectRaySphere((const f32*)from, (const f32*)dir, t, (f32*)normal, &this->world_center.x, this->radius);
}

void SphereShape::GetBounds(RVec3* lo, RVec3* hi) const {
    RVec3 c;
    RVec3 e;
    f32 r = this->radius;
    e.x = r;
    e.y = r;
    e.z = r;
    c.x = this->world_center.x;
    c.y = this->world_center.y;
    c.z = this->world_center.z;
    MulAdd(&lo->x, &c.x, &e.x, -1.0f);
    MulAdd(&hi->x, &c.x, &e.x, 1.0f);
}

void SphereShape::DrawDebug(void) {
    f32 r = this->radius;
    r = r > 0.2f ? r : 0.2f;
    DrawDebugSphere((u8*)&this->world_center.x, r, kRed);
}


// Collides this flat sphere against volume `o` by its type tag.
void FlatSphereShape::Collide(u8* other) {
    switch (((CollShape*)other)->type) {
    case 'RAGD':
        break;
    case 'FLSR':
        CollideFlatSpheres(this, (FlatSphereShape*)other);
        break;
    case 'SPHR':
        CollideSphereFlatSphere((SphereShape*)other, this);
        break;
    case 'TUBE':
        CollideTubeFlatSphere((TubeShape*)other, this);
        break;
    case 'BOX ':
        CollideFlatSphereBox(this, (BoxShape*)other, 0, 0);
        break;
    case 'GRUP':
    case 'POLY':
        ((CollShape*)other)->Collide((u8*)this);
        break;
    case 'RING':
        CollideFlatSphereRing(this, (RingVol*)other);
        break;
    default: {
        char tag[5] = "fooo";
        *(s32*)tag = ((CollShape*)other)->type;
        DebugPrint("flatsphere: Can't collide with type %s", tag);
        break;
    }
    }
}

void FlatSphereShape::CollideGround(void) {}

// Complete vertical point correction; original helper boundary and name unproven.
static inline void SetAttachedSphereY(f32* out, f32 radius, f32 attachmentHeight) {
    *out = *out + (0.06f + radius + attachmentHeight);
}

// Nothing calls this, so the linker stripped it. It must exist: it is where SphereShape's inline destructor comes out.
// The parameters are a guess (SphereShape's own).
AttachedSphereShape::AttachedSphereShape(u32 data, u32 swap) : SphereShape(data, swap) {}

// Re-centres the sphere on its attachment (offset by 0x58 / lift), then refreshes it.
void AttachedSphereShape::UpdatePosition(void) {
    u8* m = this->attach;
    PVec3A t = *(PVec3A*)(m + 0x30);
    const RVec3& ownerOffset = this->owner->offset;
    // Express the attachment point relative to its owner's origin.
    t.v[0] = t.v[0] - ownerOffset.x;
    t.v[1] = t.v[1] - ownerOffset.y;
    t.v[2] = t.v[2] - ownerOffset.z;
    // Apply the attachment lift and the sphere's actual lateral offset.
    SetAttachedSphereY(&t.v[1], this->radius, F32(m, 0xC));
    t.v[0] = t.v[0] + this->f58;
    this->center.Set(t.v[0], t.v[1], t.v[2]);
    if (this->owner) {
        AddCollVolumeOffset((u8*)this->owner, &this->center);
    }
    SphereShape::UpdatePosition();
}

// Projects v onto the plane of p's frame row 1 (the result feeds a debug view that is compiled out).
void AttachedSphereShape::OnImpulse(const RVec3* impulse, const RVec3* contact_point, int kind, void* ctx, void* by) {
    CollShape::OnImpulse(impulse, contact_point, kind, ctx, by);
    f32 d = -PSVECDotProduct(&this->frame->rot.y, impulse);
    RMtx* f = this->frame;
    f32 x = impulse->x + f->rot.y.x * d;
    f32 y = impulse->y + f->rot.y.y * d;
    f32 z = impulse->z + f->rot.y.z * d;
    RVec3 c(x, y, z);
}

void AttachedSphereShape::CollideGround(void) {
    SphereShape::CollideGround(); }

// Box volume (half sizes hx, hy, hz): a sphere bounding the largest half size, then the box fields.
BoxSphereShape::BoxSphereShape(const RMtx* m, const RVec3* c, CollVolume* o, f32 k, f32 skin, f32 a, f32 hx, f32 hy,
                               f32 hz)
    : SphereShape(o, m, k, skin, 0.5f * MaxF(hx, MaxF(hy, hz)), *c) {
    friction = a;
    half.x = 0.5f * hx;
    half.y = 0.5f * hy;
    half.z = 0.5f * hz;
    slip[0] = 0.0f;
    slip[1] = 0.0f;
    slip[2] = 0.0f;
    slip[3] = 0.0f;
    slip[4] = 0.0f;
    slip[5] = 0.0f;
    slip[6] = 0.0f;
    slip[7] = 0.0f;
    slip[8] = 0.0f;
    slip[9] = 0.0f;
    slip[10] = 0.0f;
    slip[11] = 0.0f;
    slip[12] = 0.0f;
    slip[13] = 0.0f;
    slip[14] = 0.0f;
    slip[15] = 0.0f;
    slip[16] = 0.0f;
    slip[17] = 0.0f;
    slip[18] = 0.0f;
    slip[19] = 0.0f;
    slip[20] = 0.0f;
    slip[21] = 0.0f;
    slip[22] = 0.0f;
    slip[23] = 0.0f;
}

void BoxSphereShape::Reset(void) {
    SphereShape::Reset();
    for (int i = 0; i < 24; i++) {
        slip[i] = 0.0f;
    }
}

extern f32 gPhysicsTime;  // race time
extern "C" void fn_801B3B24(u8* p, const RVec3* at, const RVec3* v);

// A box volume's per-corner slip accumulators.
struct BoxSlip {
    u8 pad0[0x64];  // offset 0x0
    RVec3 slip[8];  // offset 0x64
};

// The volume's owning body through a getter: its value is a late temporary, not a named local (CollideGround registers).
static inline RigidBody* BodyOf(CollShape* shape) { return (RigidBody*)shape->owner; }  // name unproven
// The sphere radius through a getter: keeps it the second operand of the water-depth sum (CollideGround).
static inline f32 RadiusOf(const SphereShape* sphere) { return sphere->radius; }  // name unproven

// Box (half extents at 0x58) on the ground: each of the eight corners below the track height gets a spring
// impulse, clamped friction (with its own slip accumulator at 0x64) and the bounce event. In water (surface 7)
// the box floats instead: buoyancy from the submerged depth on a bobbing water line, and drag.
void BoxSphereShape::CollideGround(void) {
    RigidBody* rb = BodyOf(this);
    int i;
    RVec3 at;
    RVec3 pos;
    RVec3 nrm;
    RVec3 v;
    int surf;
    u8* p = (u8*)this;
    at.x = this->world_center.x;
    at.y = this->world_center.y;
    at.z = this->world_center.z;
    if (ProjectPointToGround(rb->hint, &at.x, &pos, &nrm, &surf, RadiusOf(this) + 1.5f)) {
        if (surf == 7) {
            if (!this->in_water) {
                rb->VelAt(&v, &pos);
                fn_801B3B24(p, &pos, &v);
                this->in_water = 1;
            }
            this->water_height = pos.y;
        } else {
            this->in_water = 0;
            const RVec3* h = &half;
            RVec3 corners[8] = {
                RVec3(-h->x, -h->y, -h->z), RVec3(h->x, -h->y, -h->z),
                RVec3(-h->x, h->y, -h->z),  RVec3(h->x, h->y, -h->z),
                RVec3(-h->x, -h->y, h->z),  RVec3(h->x, -h->y, h->z),
                RVec3(-h->x, h->y, h->z),   RVec3(h->x, h->y, h->z),
            };
            for (i = 0; i < 8; i++) {
                RVec3 w;
                RVec3 d;
                RVec3 vel;
                RVec3 vt;
                RVec3 imp;
                RVec3 f;
                RVec3 fr;
                RMtx* m = this->frame;
                MulVecM(&w, corners + i, &m->rot);
                w.x = w.x + m->pos.x;
                w.y = w.y + m->pos.y;
                w.z = w.z + m->pos.z;
                pos.x = w.x;
                pos.z = w.z;
                pos.y = GetGroundHeightWithHint(rb->hint, w.x, w.z);
                d.x = pos.x - w.x;
                d.y = pos.y - w.y;
                d.z = pos.z - w.z;
                f32 depth = PSVECDotProduct(&d, &nrm);
                f32* acc = &((BoxSlip*)p)->slip[i].x;
                if (depth > 0.0f) {
                    rb->VelAt(&vel, &w);
                    f32 vn = PSVECDotProduct(&vel, &nrm);
                    vt.x = vel.x + nrm.x * -vn;
                    vt.y = vel.y + nrm.y * -vn;
                    vt.z = vel.z + nrm.z * -vn;
                    MulAdd(acc, acc, &vt.x, 0.016683351f);
                    f32 am = PSVECMag((const Vec*)acc);
                    if (am > 0.02f) {
                        f32 s = 0.02f / am;
                        acc[0] *= s;
                        acc[1] *= s;
                        acc[2] *= s;
                    }
                    f32 k = depth * this->stiff * (vn < 0.0f ? 1.0f : 0.2f);
                    imp.x = nrm.x * k;
                    imp.y = nrm.y * k;
                    imp.z = nrm.z * k;
                    f32 c = -3.0f * rb->mass;
                    f.x = vt.x * c;
                    f.y = vt.y * c;
                    f.z = vt.z * c;
                    f32 g = -30.0f * LoadF(&rb->mass);
                    f.x = f.x + acc[0] * g;
                    f.y = f.y + acc[1] * g;
                    f.z = f.z + acc[2] * g;
                    f32 fm = PSVECMag(&f);
                    f32 lim = k * friction;
                    if (fm > lim) {
                        f32 s = lim / fm;
                        f.x *= s;
                        f.y *= s;
                        f.z *= s;
                    }
                    imp.x += f.x;
                    imp.y += f.y;
                    imp.z += f.z;
                    VE(p)->v1C(imp, w, surf, 0);
                    f32 b = CalculateContactImpulse((u8*)&rb->mtx.pos, &vel, (u8*)&rb->worldInvI, &w, &nrm.x, rb->mass, 0.0f);
                    if (b > 0.0f) {
                        fr.x = nrm.x * b;
                        fr.y = nrm.y * b;
                        fr.z = nrm.z * b;
                        f32 ww = 0.001f > depth ? 0.001f : depth;
                        VE(p)->v20(0, fr, w, surf, 0, 0, ww);
                    }
                } else {
                    ((BoxSlip*)p)->slip[i].x = 0.0f;
                    ((BoxSlip*)p)->slip[i].y = 0.0f;
                    ((BoxSlip*)p)->slip[i].z = 0.0f;
                }
            }
        }
    } else {
        for (i = 0; i < 24; i++) {
            ((SphCache*)p)->v[i] = 0.0f;
        }
    }
    if (this->in_water) {
        RVec3 bv;
        RVec3 drag;
        RVec3 up;
        f32 sub = this->water_height - this->world_center.y + RadiusOf(this);
        rb->VelAt(&bv, &this->world_center);
        f32 now = gPhysicsTime;
        f32 ph = fmod(this->world_center.x + 6.2831855f * now / 2.0f, 6.2831855f);
        f32 s = sin(ph);
        sub += In(1.0f + s);
        if (sub > 0.0f) {
            f32 r = this->radius;
            f32 area = 3.1415927f * (r * r);
            f32 vol = 0.4f * ((4.0f / 3.0f * 3.1415927f) * r * (r * r));
            f32 speed = PSVECMag(&bv);
            f32 dk = -area * (500.0f + 10.0f * speed);
            drag.x = bv.x * dk;
            drag.y = bv.y * dk;
            drag.z = bv.z * dk;
            rb->AddForceAt(drag, this->world_center);
            f32 lift = 1000.0f + 0.1f * sub;
            sub = MinF(sub, 2.0f * RadiusOf(this));
            up.y = 9.81f * (lift * (vol * sub));
            up.x = 0.0f;
            up.z = 0.0f;
            rb->AddForceAt(up, this->world_center);
        } else {
            this->in_water = 0;
        }
    }
}

void OffsetSphereShape::vf1C(const RVec3* force, const RVec3* contact_point, int kind, void* c) {
    CollShape::vf1C(force, contact_point, kind, c); }

void OffsetSphereShape::Reset(void) {
    SphereShape::Reset();
    this->center.x = this->localOffset.x;
    this->center.y = this->localOffset.y;
    this->center.z = this->localOffset.z;
    this->b78 = 0;
}

SphereGroup::SphereGroup(const RMtx* a, CollVolume* b) : CollShape(a, b, 'GRUP', 0.0f, 0.0f) {
    this->base_radius = 0.0f;
    this->radius = 0.0f;
    this->box_half_z = 0.0f;
    this->box_half_y = 0.0f;
    this->box_half_x = 0.0f;
    this->count = 0;
    this->child = 0;
    this->last_update_frame = -1;
}

SphereGroup::~SphereGroup(void) {
    for (int i = 0; i < this->count; i++) {
        delete this->vols[i];
    }
    delete (CollShape*)this->child;
}

// Provisional original ownership: out-of-line destructors in retail function order.
OrientedBoxShape::~OrientedBoxShape(void) {}

void SphereGroup::UpdatePosition(void) {
    ((CollShape*)this->child)->UpdatePosition(); }

void UpdateSphereGroup(SphereGroup* group) {
    if (gPhysicsFrame != group->last_update_frame) {
        group->last_update_frame = gPhysicsFrame;
        for (int i = 0; i < group->count; i++) {
            group->vols[i]->UpdatePosition();
        }
    }
}

void SphereGroup::GetBounds(RVec3* lo, RVec3* hi) const {
    RVec3 c;
    RVec3 e;
    f32 r = this->radius;
    u8* o = (u8*)this->frame;
    e.x = r;
    e.y = r;
    e.z = r;
    c.x = ((RMtx*)o)->pos.x;
    c.y = ((RMtx*)o)->pos.y;
    c.z = ((RMtx*)o)->pos.z;
    MulAdd(&lo->x, &c.x, &e.x, -1.0f);
    MulAdd(&hi->x, &c.x, &e.x, 1.0f);
}

void AddSphereToGroup(CollShape* shape, SphereShape* sphere);

// Adds a sphere part (radius r) at c to the group.
void AddSpherePart(CollShape* grp, const RVec3& center, const RVec3&, f32 sphere_radius, f32 stiffness, f32 skin, f32, f32) {
    SphereShape* sphere = new ("SphereGroupPart") SphereShape(grp->owner, grp->frame, stiffness, skin, sphere_radius, center);
    AddSphereToGroup(grp, sphere);
}

void AddSphereToGroup(CollShape* shape, SphereShape* sphere) {
    SphereGroup* group = (SphereGroup*)shape;
    group->vols[group->count] = sphere;
    SpherePart* e = &group->parts[group->count];
    e->x = sphere->center.x;
    e->y = sphere->center.y;
    e->z = sphere->center.z;
    e->radius = sphere->radius;
    group->vols[group->count]->SetSurface(group->surface);
    f32 m = PSVECMag(&sphere->center);
    f32 r = 0.5f + (m + sphere->radius);
    if (r > group->radius) {
        group->radius = r;
        group->base_radius = r;
    }
    group->count++;
}

void SetSphereGroupBox(CollShape* grp, CollShape* box) {
    ((SphereGroup*)grp)->child = (u8*)box;
    ((SphereGroup*)grp)->box_half_x = ((BoxShape*)box)->half.x;
    ((SphereGroup*)grp)->box_half_y = ((BoxShape*)box)->half.y;
    ((SphereGroup*)grp)->box_half_z = ((BoxShape*)box)->half.z;
}


// Squared distance between the frame centres of p and q.
static inline f32 CentreDist2(SphereGroup* group, SphereGroup* other_group) {
    RVec3 d;
    RMtx* fq = other_group->frame;
    RMtx* fp = group->frame;
    d.x = fp->pos.x - fq->pos.x;
    d.y = fp->pos.y - fq->pos.y;
    d.z = fp->pos.z - fq->pos.z;
    return PSVECDotProduct(&d, &d);
}

// d = p's frame centre relative to box q's centre.
static inline void FromBoxCentre(RVec3* d, SphereGroup* group, BoxShape* box) {
    RVec3 c = GetShapePosition(box);
    RMtx* fp = group->frame;
    d->x = fp->pos.x - c.x;
    d->y = fp->pos.y - c.y;
    d->z = fp->pos.z - c.z;
}

// Collides sphere group p against volume q by q's type tag: groups (the heavier side drives), boxes (each member
// in box space, then the owning car's wheels clamped onto the box), spheres, tubes, rings, ragdolls, polygon
// volumes and polygon meshes (each member, then the car's wheels against the volume or mesh).

static inline f32 GroupBodyMass(const u8* body) { return ((const RigidBody*)body)->mass; }
static inline void HitGroup(SphereGroup* group, SphereGroup* other_group) {
    u8* pb;
    u8* qb = (u8*)other_group->owner;
    if (qb && (pb = (u8*)group->owner) != 0 && GroupBodyMass(pb) < GroupBodyMass(qb)) {
        ((CollShape*)other_group)->Collide((u8*)group);
        return;
    }
    f32 dd = CentreDist2(group, other_group);
    f32 r = group->radius + other_group->radius;
    if (dd < r * r) {
        UpdateSphereGroup(other_group);
        for (int i = 0; i < other_group->count; i++) {
            CollideSphereWithBox((SphereShape*)other_group->vols[i], (BoxShape*)group->child, 0, 0);
        }
    }
}

void SphereGroup::Collide(u8* q) {
    RVec3* h;
    s32 type = ((CollShape*)q)->type;
    if (type == 'GRUP') {
        HitGroup(this, (SphereGroup*)q);
    } else if (type == 'BOX ') {
        RVec3 d;
        FromBoxCentre(&d, this, (BoxShape*)q);
        f32 xDistance = __fabs(PSVECDotProduct(&d, &((BoxShape*)q)->frame->rot.x));
        f32 xExtent = ((BoxShape*)q)->half.x;
        f32 xLimit = this->radius + xExtent;
        if (!(xDistance < xLimit)) {
            return;
        }
        f32 zDistance = __fabs(PSVECDotProduct(&d, &((BoxShape*)q)->frame->rot.z));
        f32 zExtent = ((BoxShape*)q)->half.z;
        f32 zLimit = this->radius + zExtent;
        if (zDistance < zLimit) {
            u8* pb;
            RMtx* f = ((BoxShape*)q)->frame;
            pb = (u8*)this->owner;
            RVec3 l;
            l.x = ((RigidBody*)pb)->mtx.pos.x - f->pos.x;
            l.y = ((RigidBody*)pb)->mtx.pos.y - f->pos.y;
            l.z = ((RigidBody*)pb)->mtx.pos.z - f->pos.z;
            f32 x = Dot3(l.x, f->rot.x.x, l.y, f->rot.x.y, l.z, f->rot.x.z);
            f32 y = Dot3(l.x, f->rot.y.x, l.y, f->rot.y.y, l.z, f->rot.y.z);
            f32 z = Dot3(l.x, f->rot.z.x, l.y, f->rot.z.y, l.z, f->rot.z.z);
            l.x = x;
            l.y = y;
            l.z = z;
            UpdateSphereGroup(this);
            for (int i = 0; i < this->count; i++) {
                CollideSphereWithBox((SphereShape*)this->vols[i], (BoxShape*)q, 0, &l);
            }
            u8* car;
            if (((BoxShape*)q)->surface < 8 && IsCarObj(car = (u8*)this->owner)) {
                int id = ((CarBody*)car)->index;
                for (int w = 0; w < 4; w++) {
                    PVec3A wp;
                    RVec3 bl;
                    RVec3 bw;
                    RVec3 n;
                    GetMassListWheelPos(id, w, &wp);
                    RMtx* m = ((BoxShape*)q)->frame;
                    bl.x = wp.v[0] - m->pos.x;
                    bl.y = wp.v[1] - m->pos.y;
                    bl.z = wp.v[2] - m->pos.z;
                    f32 bx = Dot3(bl.x, m->rot.x.x, bl.y, m->rot.x.y, bl.z, m->rot.x.z);
                    f32 by = Dot3(bl.x, m->rot.y.x, bl.y, m->rot.y.y, bl.z, m->rot.y.z);
                    f32 bz = Dot3(bl.x, m->rot.z.x, bl.y, m->rot.z.y, bl.z, m->rot.z.z);
                    bl.x = bx;
                    bl.y = by;
                    bl.z = bz;
                    f32 ex = ((BoxShape*)q)->half.x;
                    f32 ey = ((BoxShape*)q)->half.y;
                    f32 ez = ((BoxShape*)q)->half.z;
                    bl.x = ClampExt(bl.x, ex);
                    bl.y = ClampExt(bl.y, ey);
                    bl.z = ClampExt(bl.z, ez);
                    m = ((BoxShape*)q)->frame;
                    MulVecM(&bw, &bl, &m->rot);
                    bw.x = bw.x + m->pos.x;
                    bw.y = bw.y + m->pos.y;
                    bw.z = bw.z + m->pos.z;
                    n.x = wp.v[0] - bw.x;
                    n.y = wp.v[1] - bw.y;
                    n.z = wp.v[2] - bw.z;
                    f32 len = PSVECMag(&n);
                    if (len > 0.01f) {
                        f32 inv = 1.0f / len;
                        n.x *= inv;
                        n.y *= inv;
                        n.z *= inv;
                        BlendCarContact(id, w, &bw, (PVec3A*)&n);
                    }
                }
            }
        }
    } else if (type == 'SPHR' || type == 'FLSR') {
        PVec3A c = *(PVec3A*)&((OrientedBoxShape*)this->child)->centre;
        u8* pb = (u8*)this->owner;
        if (pb) {
            c.v[0] = c.v[0] + ((CollVolume*)pb)->offset.x;
            c.v[1] = c.v[1] + ((CollVolume*)pb)->offset.y;
            c.v[2] = c.v[2] + ((CollVolume*)pb)->offset.z;
        }
        if (((CollShape*)q)->type == 'SPHR') {
            CollideSphereWithBox((SphereShape*)q, (BoxShape*)this->child, (RVec3*)&c, 0);
        } else {
            CollideFlatSphereBox((FlatSphereShape*)q, (BoxShape*)this->child, (RVec3*)&c, 0);
        }
    } else if (type == 'TUBE') {
        CollideTubeBox((TubeShape*)q, (BoxShape*)this->child);
    } else if (type == 'RING') {
        UpdateSphereGroup(this);
        for (int i = 0; i < this->count; i++) {
            CollideSphereRing((SphereShape*)this->vols[i], (RingVol*)q);
        }
    } else if (type == 'RAGD') {
        ((CollShape*)q)->Collide((u8*)this);
    } else if (type == 'POLY') {
        int id;
        u8* car;
        UpdateSphereGroup(this);
        for (int i = 0; i < this->count; i++) {
            ((CollShape*)q)->Collide((u8*)this->vols[i]);
        }
        car = (u8*)this->owner;
        if (IsCarObj(car)) {
            id = ((CarBody*)car)->index;
            for (int w = 0; w < 4; w++) {
                PVec3A wp;
                RVec3 n;
                RVec3 hit;
                RVec3 vel;
                f32 depth;
                GetMassListWheelPos(id, w, &wp);
                TScale(&vel, &((CarBody*)car)->mtx.rot.x, 0.3048f);
                if (CollideSpherePolyhedron(wp.v, (u32)q, &hit.x, &depth, &n.x, vel, 1.0f)) {
                    BlendCarContact(id, w, &hit, (PVec3A*)&n);
                }
            }
        }
    } else if (type == 'PMSH') {
        u8* car;
        UpdateSphereGroup(this);
        for (int i = 0; i < this->count; i++) {
            ((CollShape*)q)->Collide((u8*)this->vols[i]);
        }
        car = (u8*)this->owner;
        if (IsCarObj(car)) {
            int id = ((CarBody*)car)->index;
            for (int w = 0; w < 4; w++) {
                RVec3 hits[64];
                PVec3A wp;
                PVec3A c;
                PVec3A d;
                int n;
                GetMassListWheelPos(id, w, &wp);
                c = wp;
                MulAdd(c.v, c.v, &((CarBody*)car)->mtx.rot.y.x, 1.1f);
                n = 64;
                FindSphereMeshContacts(((MeshShape*)q)->mesh, (RVec3*)c.v, hits, &n, (u32)((MeshShape*)q)->frame, 2.0f);
                for (int k = 0; k < n; k++) {
                    h = &hits[k];
                    d.v[0] = c.v[0] - h->x;
                    d.v[1] = c.v[1] - h->y;
                    d.v[2] = c.v[2] - h->z;
                    f32 len = PSVECMag((const Vec*)d.v);
                    if (len > 0.001f) {
                        f32 inv = 1.0f / len;
                        d.v[0] *= inv;
                        d.v[1] *= inv;
                        d.v[2] *= inv;
                        BlendCarContact(id, w, h, &d);
                    }
                }
            }
        }
    }
}

// Per-frame update of the sphere group; with a track mesh loaded and a car owner, each of its 4 wheels
// (moved by the car's velocity) is tested against the mesh and every hit reported to the car.
void SphereGroup::CollideGround(void) {
    RVec3 hits[64];
    PVec3A wp;
    PVec3A c;
    PVec3A d;
    int n;
    u8* car;
    UpdateSphereGroup(this);
    for (int i = 0; i < this->count; i++) {
        this->vols[i]->CollideGround();
    }
    if (gTrackCollisionMesh) {
        car = (u8*)this->owner;
        if (IsCarObj(car)) {
            int id = ((CarBody*)car)->index;
            for (int w = 0; w < 4; w++) {
                GetMassListWheelPos(id, w, &wp);
                c = wp;
                MulAdd(c.v, c.v, &((CarBody*)car)->mtx.rot.y.x, 1.0f);
                n = 64;
                FindSphereMeshContacts(gTrackCollisionMesh, (RVec3*)c.v, hits, &n, 0, 2.0f);
                for (int k = 0; k < n; k++) {
                    RVec3* h = &hits[k];
                    d.v[0] = c.v[0] - h->x;
                    d.v[1] = c.v[1] - h->y;
                    d.v[2] = c.v[2] - h->z;
                    f32 len = PSVECMag((const Vec*)d.v);
                    if (len > 0.001f) {
                        f32 inv = 1.0f / len;
                        d.v[0] *= inv;
                        d.v[1] *= inv;
                        d.v[2] *= inv;
                        BlendCarContact(id, w, h, &d);
                    }
                }
            }
        }
    }
}

// Sweeps a ray against the group: a cheap slab test on the bounding sphere, then each member.
int SphereGroup::IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* out) {
    const f32* c = &this->frame->pos.x;
    f32 d[3];
    d[0] = c[0] - ((const f32*)from)[0];
    d[1] = c[1] - ((const f32*)from)[1];
    d[2] = c[2] - ((const f32*)from)[2];
    f32 proj = PSVECDotProduct((const Vec*)d, dir);
    f32 rad = this->radius;
    if (proj >= -rad && proj < *t + rad) {
        UpdateSphereGroup(this);
        int hit = 0;
        for (int i = 0; i < this->count; i++) {
            SphereShape* sphere = (SphereShape*)this->vols[i];
            if (IntersectRaySphere((f32*)from, (f32*)dir, t, (f32*)out, &sphere->world_center.x, sphere->radius)) {
                hit = 1;
            }
        }
        return hit;
    }
    return 0;
}

void SphereGroup::Reset(void) {
    for (int i = 0; i < this->count; i++) {
        this->vols[i]->Reset();
    }
    this->last_update_frame = -1;
}

void SphereGroup::vf44(u32 v) {
    this->x1C = v;
    ((CollShape*)this->child)->vf44(v);
    for (int i = 0; i < this->count; i++) {
        this->vols[i]->vf44(v);
    }
}

void CollShape::vf44(u32 v) {
    this->x1C = v; }

void SphereGroup::SetSurface(int v) {
    this->surface = v;
    ((CollShape*)this->child)->SetSurface(v);
    for (int i = 0; i < this->count; i++) {
        this->vols[i]->SetSurface(v);
    }
}

void SphereGroup::DrawDebug(void) {
    ((CollShape*)this->child)->DrawDebug();
    for (int i = 0; i < this->count; i++) {
        this->vols[i]->DrawDebug();
    }
}

// Scales the group and its members by s.
void ScaleSphereGroup(SphereGroup* group, f32 s) {
    group->radius = group->base_radius * s;
    for (int i = 0; i < group->count; i++) {
        SpherePart* e = &group->parts[i];
        RVec3 t;
        t.x = e->x * s;
        t.y = e->y * s;
        t.z = e->z * s;
        ((SphereShape*)group->vols[i])->center = t;
        ((SphereShape*)group->vols[i])->radius = e->radius * s;
    }
    f32 x = group->box_half_x * s;
    f32 y = group->box_half_y * s;
    f32 z = group->box_half_z * s;
    u8* b = group->child;
    ((BoxShape*)b)->half.x = x;
    ((BoxShape*)b)->half.y = y;
    ((BoxShape*)b)->half.z = z;
}

TubeBase::TubeBase(u32 a, u32 swap) : CollShape(a, swap) {
    if (swap) {
        SwapWord(&this->rad);
        SwapWord(&this->half);
        if (this->surface == 0x3EB) {
            this->rad += 3.35f;
        }
    }
}

// Ray from + t*dir against the capsule's side (axis clamped to +-half length 0x28, radius 0x24):
// the hit if it lies in (0, *t), with its normal.
static inline f32 ClampF(f32 v, f32 lo, f32 hi) {
    v = hi < v ? hi : v;
    return v > lo ? v : lo;
}

int TubeBase::IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* n) {
    PVec3A hit;
    PVec3A on;
    f32 tr = 0.0f;
    f32 s = 0.0f;
    RMtx* m = this->frame;
    f32* axis = &m->rot.z.x;
    f32* org = &m->pos.x;
    if (ClosestApproachOfLines((const f32*)from, (const f32*)dir, org, axis, &tr, &s)) {
        s = ClampF(s, -this->half, this->half);
        if (tr > 0.0f && tr < *t) {
            MulAdd(hit.v, (const f32*)from, (const f32*)dir, tr);
            MulAdd(on.v, org, axis, s);
            f32 d2 = PSVECSquareDistance((const Vec*)hit.v, (const Vec*)on.v);
            f32 r = this->rad;
            if (d2 < r * r) {
                ((f32*)n)[0] = hit.v[0] - on.v[0];
                ((f32*)n)[1] = hit.v[1] - on.v[1];
                ((f32*)n)[2] = hit.v[2] - on.v[2];
                f32 len = PSVECMag(n);
                f32 k = 0.001f;
                f32 inv = 1.0f / (k > len ? k : len);
                ((f32*)n)[0] *= inv;
                ((f32*)n)[1] *= inv;
                ((f32*)n)[2] *= inv;
                *t = tr;
                return 1;
            }
        }
    }
    return 0;
}

// Axis + centre of a tube volume (plain data, copied as words).
struct TubeSeg {
    f32 dir[3];  // offset 0x0
    f32 mid[3];  // offset 0xC
};

void DrawLineSegment(f32* a, f32* b, u32 color, f32 r);


// Debug-draws the tube as a capsule.
void TubeBase::DrawDebug(void) {
    TubeSeg s = *(TubeSeg*)&this->frame->rot.z;
    f32 a[3];
    f32 b[3];
    MulAdd(a, s.mid, s.dir, this->half);
    MulAdd(b, s.mid, s.dir, -this->half);
    DrawLineSegment(a, b, 0x40FFFF00, 2.0f * this->rad);
}

TubeShape::TubeShape(u32 a, u32 swap) : TubeBase(a, swap) {}

// Axis-aligned bounds of the volume: both axis end points (org +- axis * k), widened by k.
void TubeShape::GetBounds(RVec3* lo, RVec3* hi) const {
    RMtx* m = this->frame;
    f32 k = LoadF(&this->rad);
    RVec3 org = m->pos;
    RVec3 axis = m->rot.z;
    RVec3 a;
    RVec3 b;
    MulAdd(&a.x, &org.x, &axis.x, k);
    MulAdd(&b.x, &org.x, &axis.x, -k);
    *lo = VMin(RVec3(a.x - k, a.y - k, a.z - k), RVec3(b.x - k, b.y - k, b.z - k));
    *hi = VMax(RVec3(a.x + k, a.y + k, a.z + k), RVec3(b.x + k, b.y + k, b.z + k));
}


// Collides this tube against volume `o` by its type tag.
void TubeShape::Collide(u8* o) {
    switch (((CollShape*)o)->type) {
    case 'RAGD':
    case 'POLY':
    case 'RING':
        break;
    case 'FLSR':
        CollideTubeFlatSphere(this, (FlatSphereShape*)o);
        break;
    case 'SPHR':
        SphereCollideTube(o, (u32)this);
        break;
    case 'BOX ':
        CollideTubeBox(this, (BoxShape*)o);
        break;
    case 'TUBE':
        CollideCapsuleCapsule(this, (TubeShape*)o);
        break;
    case 'GRUP':
        CollideTubeBox(this, (BoxShape*)((SphereGroup*)o)->child);
        break;
    default:
        DebugPrint("Unsupported collision type: Tube-%x", ((CollShape*)o)->type);
        break;
    }
}

// Collides the tube's two end caps as spheres.
void TubeShape::CollideGround(void) {
    RVec3 a;
    RVec3 b;
    RVec3 zero;
    RVec3 dir = this->frame->rot.z;
    RVec3 mid = this->frame->pos;
    f32 h = this->half;
    MulAdd(&a.x, &mid.x, &dir.x, h);
    MulAdd(&b.x, &mid.x, &dir.x, -h);
    f32 r = this->rad;
    zero.Set(0.0f, 0.0f, 0.0f);
    ResolveSphereGroundCollision(this, &a.x, &zero.x, r);
    ResolveSphereGroundCollision(this, &b.x, &zero.x, r);
}

void TubeShape::DrawDebug(void) {
    if (this->surface < 1000) {
        f32 x = this->rad;
        f32 z = this->half;
        ScaleAndDrawDebugFrame((u8*)this->frame, x, x, z, 0x40FFFF00);
    } else {
        f32 x = this->rad;
        f32 z = this->half;
        ScaleAndDrawDebugFrame((u8*)this->frame, x, x, z, 0x4000FF80);
    }
}

BoxShape::BoxShape(u32 a, u32 swap) : CollShape(a, swap) {
    if (swap) {
        SwapWord(&this->half);
        SwapWord(&this->half.y);
        SwapWord(&this->half.z);
        SwapWord(&this->radius);
        SwapWord(&this->linked_ends);
    }
}

void BoxShape::Collide(u8* obj) {
    switch (((CollShape*)obj)->type) {
    case 'FLSR':
        CollideFlatSphereBox((FlatSphereShape*)obj, this, 0, 0);
        break;
    case 'SPHR':
        CollideSphereWithBox((SphereShape*)obj, this, 0, 0);
        break;
    case 'TUBE':
        CollideTubeBox((TubeShape*)obj, this);
        break;
    case 'GRUP':
        ((CollShape*)obj)->Collide((u8*)this);
        break;
    }
}

int BoxShape::IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* n) {
    f32 z = this->half.z;
    f32 y = this->half.y;
    f32 x = this->half.x;
    if (IntersectRayBox(from, dir, (f32*)t, (RMtx*)this->vf50(), x, y, z)) {
        n->x = 0.0f;
        n->y = 1.0f;
        n->z = 0.0f;
        return 1;
    }
    return 0;
}

RVec3 GetShapePosition(BoxShape* box) {
    RMtx* o = (RMtx*)box->vf50();
    return o->pos;
}

// Axis-aligned bounds of the box: its 8 corners (+-hx, +-hy, +-hz) through the volume's frame.
static inline void BoxCorners(RVec3* corners, f32 half_x, f32 half_y, f32 half_z) {
    f32 nz;
    f32 ny;
    f32 nx;
    ny = -half_y;
    nx = -half_x;
    nz = -half_z;
    corners[0].y = half_y; corners[0].x = half_x; corners[0].z = half_z;
    corners[1].x = nx; corners[1].y = half_y; corners[1].z = half_z;
    corners[2].x = half_x; corners[2].y = ny; corners[2].z = half_z;
    corners[3].x = nx; corners[3].y = ny; corners[3].z = half_z;
    corners[4].x = half_x; corners[4].y = half_y; corners[4].z = nz;
    corners[5].x = nx; corners[5].y = half_y; corners[5].z = nz;
    corners[6].x = half_x; corners[6].y = ny; corners[6].z = nz;
    corners[7].x = nx; corners[7].y = ny; corners[7].z = nz;
}

void BoxShape::GetBounds(RVec3* lo, RVec3* hi) const {
    RVec3 corners[8];
    BoxCorners(corners, this->half.x, this->half.y, this->half.z);
    RVec3 w;
    *lo = ((RMtx*)VE(((const u8*)this))->v50())->pos;
    *hi = ((RMtx*)VE(((const u8*)this))->v50())->pos;
    for (int i = 0; i < 8; i++) {
        RMtx* m = (RMtx*)VE(((const u8*)this))->v50();
        MulVecM(&w, &corners[i], &m->rot);
        w.x = w.x + m->pos.x;
        w.y = w.y + m->pos.y;
        w.z = w.z + m->pos.z;
        lo->x = lo->x < w.x ? lo->x : w.x;
        lo->y = lo->y < w.y ? lo->y : w.y;
        lo->z = lo->z < w.z ? lo->z : w.z;
        hi->x = MaxF(hi->x, w.x);
        hi->y = hi->y > w.y ? hi->y : w.y;
        hi->z = hi->z > w.z ? hi->z : w.z;
    }
}

void BoxShape::DrawDebug(void) {
    PlainValMatrix* src = (PlainValMatrix*)this->vf50();
    PlainValMatrix x;
    x = *src;
    const RVec3* c = &this->half;
    f32 cz = c->z;
    f32 cy = c->y;
    f32 cx = c->x;
    ScaleAndDrawDebugFrame((u8*)&x, cx, cy, cz, 0x50000000);
}

OrientedBoxShape::OrientedBoxShape(const RMtx* a, const RVec3& c, CollVolume* b, f32 s0, f32 s1, f32 hx, f32 hy, f32 hz)
    : BoxShape(b, a, s0, s1, hx - 0.2f, hy - 0.2f, hz - 0.2f) {
    this->centre.x = c.x;
    this->centre.y = c.y;
    this->centre.z = c.z;
}

// Takes the frame's rotation (0x44), then the world centre (0x68) = frame * local centre (0x38).
void OrientedBoxShape::UpdatePosition(void) {
    RMtx* f = this->frame;
    this->pose.rot = f->rot;
    MulVecM(&this->pose.pos, &this->centre, &f->rot);
    this->pose.pos.x = this->pose.pos.x + f->pos.x;
    this->pose.pos.y = this->pose.pos.y + f->pos.y;
    this->pose.pos.z = this->pose.pos.z + f->pos.z;
}

RagdollShape::RagdollShape(const RMtx* frame, void* strip, CollVolume* owner, f32 r) : CollShape(frame, owner, 'RAGD', 1.0f, 1.0f) {
    ((void*&)this->f30) = strip;
    SetRagdollShapeParams(this, r, 0, -1);
}

void SetRagdollShapeParams(RagdollShape* ragdoll, f32 r, u32 a, u32 b) {
    ragdoll->radius = r;
    ragdoll->f28 = a;
    ragdoll->f2C = b;
}

void RagdollShape::GetBounds(RVec3* lo, RVec3* hi) const {
    f32 r = this->radius;
    RMtx* o = this->frame;
    RVec3 e;
    e.x = 1.0f;
    e.y = 1.0f;
    e.z = 1.0f;
    MulAdd(&lo->x, &o->pos.x, &e.x, -r);
    MulAdd(&hi->x, &o->pos.x, &e.x, r);
}

void GetPSysParticles(s32 sys, s32* part_count, RVec3** points, s32* stride);

static inline f32 DistSq(const RVec3* a, const RVec3* b) {
    RVec3 d;
    d.x = a->x - b->x;
    d.y = a->y - b->y;
    d.z = a->z - b->z;
    return PSVECDotProduct(&d, &d);
}

// Moves frame x by c, given in its own axes.
static inline void Shift(RMtx* x, const RVec3* c) {
    RVec3 w;
    MulVecM(&w, c, &x->rot);
    x->pos.x += w.x;
    x->pos.y += w.y;
    x->pos.z += w.z;
}

// Particle sphere against an object: a group collides its box-shaped body (moving with the car, if any), a
// box itself; the particle system resolves the contact and a hard push plays the hit sound.
// A box's half extents, read z first (from the load order). Name unproven.
static inline RVec3 HalfExtents(BoxShape* box) {
    f32 x;
    f32 y;
    f32 z;
    z = box->half.z;
    y = box->half.y;
    x = box->half.x;
    return RVec3(x, y, z);
}
static inline f32 BoxRad(BoxShape* box) { return box->radius; }


void RagdollShape::Collide(u8* other) {
    if (((CollShape*)other)->type == 'GRUP') {
        f32 dd = DistSq(&this->frame->pos, &((CollShape*)other)->frame->pos);
        f32 r = this->radius + ((CollShape*)other)->Radius();
        if (dd < r * r) {
            u8* box = ((SphereGroup*)other)->child;
            RVec3 c = ((OrientedBoxShape*)box)->centre;
            RVec3 vel;
            vel.x = 0.0f;
            vel.y = 0.0f;
            vel.z = 0.0f;
            RVec3 spin;
            spin.x = 0.0f;
            spin.y = 0.0f;
            spin.z = 0.0f;
            RMtx x;
            RigidBody* body = (RigidBody*)((CollShape*)other)->owner;
            if (body) {
                vel = body->vel;
                spin = body->avel;
                c.x += body->offset.x;
                c.y += body->offset.y;
                c.z += body->offset.z;
            }
            x = *((OrientedBoxShape*)box)->vf54();
            Shift(&x, &c);
            RVec3 at;
            RVec3 push;
            PushPSysFromBox((PSys*)this->f30, &x, HalfExtents((BoxShape*)box), vel, spin, this->f28, this->f2C, &at, &push);
            if (PSVECDotProduct(&push, &push) > 10.0f) {
                ProcessCollisionResponse(other, 0, at, push, RVec3(0.0f, 1.0f, 0.0f), this->surface);
            }
        }
    } else if (((CollShape*)other)->type == 'BOX ') {
        f32 dd = DistSq(&this->frame->pos, &((RMtx*)((BoxShape*)other)->vf50())->pos);
        f32 r = this->radius + BoxRad((BoxShape*)other);
        if (dd < r * r) {
            RVec3 vel;
            vel.x = 0.0f;
            vel.y = 0.0f;
            vel.z = 0.0f;
            RVec3 spin;
            spin.x = 0.0f;
            spin.y = 0.0f;
            spin.z = 0.0f;
            RigidBody* body = (RigidBody*)((CollShape*)other)->owner;
            if (body) {
                vel = body->vel;
                spin = body->avel;
            }
            PushPSysFromBox((PSys*)this->f30, (const RMtx*)((BoxShape*)other)->vf50(), HalfExtents((BoxShape*)other), vel, spin, 0, -1, 0, 0);
        }
    } else if (((CollShape*)other)->type == 'POLY') {
        s32 n = 0;
        RVec3* pts;
        s32 stride;
        GetPSysParticles(this->f30, &n, &pts, &stride);
        for (int i = 0; i < n; i++) {
            RVec3 hit;
            f32 depth;
            RVec3 dir;
            if (CollideSpherePolyhedron(&pts[i].x, (u32)other, &hit.x, &depth, &dir.x, RVec3(0.0f, 0.0f, 0.0f), 0.25f)) {
                MulAdd(&pts[i].x, &pts[i].x, &dir.x, depth);
            }
        }
    }
}

RMtx* OrientedBoxShape::vf54(void) {
    return &this->pose; }

f32 SphereGroup::Radius(void) {
    return this->radius; }

void RagdollShape::DrawDebug(void) {
    DrawDebugSphere((u8*)&this->frame->pos, this->radius, kRed); }

RingVol::RingVol(u32 a, u32 swap) : CollShape(a, swap) {
    if (swap) {
        SwapWord(&this->inner);
        SwapWord(&this->ring);
    }
}


// Collides this ring against volume `o` by its type tag.
void RingVol::Collide(u8* other) {
    switch (((CollShape*)other)->type) {
    case 'POLY':
        break;
    case 'SPHR':
        CollideSphereRing((SphereShape*)other, this);
        break;
    case 'GRUP':
        for (int i = 0; i < ((SphereGroup*)other)->count; i++) {
            CollideSphereRing((SphereShape*)((SphereGroup*)other)->vols[i], this);
        }
        break;
    case 'BOX ':
        if (!gRingVsBoxWarned) {
            gRingVsBoxWarned = 1;
            DebugPrint("%s", "Unsupported collision type: Ring-box");
        }
        break;
    case 'RAGD':
        if (!gRingVsRagdollWarned) {
            gRingVsRagdollWarned = 1;
            DebugPrint("%s", "Unsupported collision type: Ring-Ragdoll");
        }
        break;
    case 'FLSR':
        CollideFlatSphereRing((FlatSphereShape*)other, this);
        break;
    default:
        GamePanic("Unsupported collision type: Ring-%x", ((CollShape*)other)->type);
        break;
    }
}

void RingVol::CollideGround(void) {}

// Axis-aligned bounds: the 8 corners of the local box (+-(r + h), +-(r + h), +-h) through the frame.
void RingVol::GetBounds(RVec3* lo, RVec3* hi) const {
    f32 h = this->ring;
    f32 a = this->inner + h;
    RVec3 corners[8] = {
        RVec3(-a, -a, -h), RVec3(-a, -a, h), RVec3(-a, a, -h), RVec3(-a, a, h),
        RVec3(a, -a, -h),  RVec3(a, -a, h),  RVec3(a, a, -h),  RVec3(a, a, h),
    };
    RVec3 w;
    *lo = this->frame->pos;
    *hi = this->frame->pos;
    for (int i = 0; i < 8; i++) {
        RMtx* m = this->frame;
        MulVecM(&w, &corners[i], &m->rot);
        w.x = w.x + m->pos.x;
        w.y = w.y + m->pos.y;
        w.z = w.z + m->pos.z;
        lo->x = lo->x < w.x ? lo->x : w.x;
        lo->y = lo->y < w.y ? lo->y : w.y;
        lo->z = lo->z < w.z ? lo->z : w.z;
        hi->x = MaxF(hi->x, w.x);
        hi->y = MaxF(hi->y, w.y);
        hi->z = MaxF(hi->z, w.z);
    }
}

void RingVol::DrawDebug(void) {
    DrawDebugSphere((u8*)&this->frame->pos, this->inner + this->ring, kRed); }

PolyShape::PolyShape(const RMtx* a, const PolyPlane* planes, s32 n, const RVec3* lo, const RVec3* hi, f32 f1, f32 f2) : CollShape(a, (CollVolume*)0, 'POLY', f1, f2) {
    this->num_curves = 0;
    this->n = n;
    for (int i = 0; i < this->n; i++) {
        this->planes[i] = planes[i];
    }
    this->lo.x = lo->x;
    this->lo.y = lo->y;
    this->lo.z = lo->z;
    this->hi.x = hi->x;
    this->hi.y = hi->y;
    this->hi.z = hi->z;
}


// Polyhedron volume ('POLY') from the named table: extents, then its "plane" (n, k) and
// "curve" (center, axis, radius) entries.
PolyShape::PolyShape(const RMtx* id, const char* name, f32 s0, f32 s1) : CollShape(id, 0, 'POLY', s0, s1) {
    PolyPlane* pl;
    ValueNode* n;
    ValueTable* t;
    ValueNode* ext;
    int i;
    t = LoadValueTable(name);
    this->n = 0;
    this->num_curves = 0;
    ext = t->FindChild("extents");
    this->lo = ext->GetVec3("min");
    this->hi = ext->GetVec3("max");
    for (i = 0; (n = (ValueNode*)t->GetChild(i)) != 0; i++) {
        if (strcmp(n->GetName(), "plane") == 0) {
            pl = &this->planes[this->n++];
            pl->n = n->GetVec3("n");
            pl->d = n->GetFloat("k");
        } else if (strcmp(n->GetName(), "curve") == 0) {
            PolyCurve* c;
            c = &this->curves[this->num_curves++];
            c->center = n->GetVec3("center");
            c->axis = n->GetVec3("axis");
            c->radius = n->GetFloat("radius");
        }
    }
    FreeValueTable(t);
}

// Axis-aligned bounds of the extents (0x24 min, 0x30 max) through the frame, padded by 1.5 in x and z.
// Helper name/boundary unproven: translate one complete rotated point (both corners of a polygon's bounds).
static inline void TranslatePolyPointInputs(RVec3* out, const RMtx* frame, f32 x, f32 y, f32 z) {
    out->x = x + frame->pos.x;
    out->y = y + frame->pos.y;
    out->z = z + frame->pos.z;
}

void PolyShape::GetBounds(RVec3* lo, RVec3* hi) const {
    RVec3 b;
    RVec3 a;
    RMtx* f = this->frame;
    MulVecM(&a, &this->lo, &f->rot);
    TranslatePolyPointInputs(&a, f, a.x, a.y, a.z);
    RMtx* g = this->frame;
    MulVecM(&b, &this->hi, &g->rot);
    f32 firstX = LoadF(&a.x);
    TranslatePolyPointInputs(&b, g, LoadF(&b.x), LoadF(&b.y), LoadF(&b.z));
    // Unproven spelling: walk the two required endpoint copies.
    RVec3* output = hi;
    const RVec3* endpoint = &a;
    int remaining = 2;
    while (remaining--) {
        output->x = firstX;
        output->y = endpoint->y;
        output->z = endpoint->z;
        endpoint = output;
        output = lo;
    }
    f32 lx = lo->x;
    lo->x = lx < b.x ? lx : b.x;
    lo->y = lo->y < b.y ? lo->y : b.y;
    lo->z = lo->z < b.z ? lo->z : b.z;
    f32 bx = b.x;
    f32 hx = hi->x;
    hi->x = hx > bx ? hx : bx;
    hi->y = hi->y > b.y ? hi->y : b.y;
    hi->z = hi->z > b.z ? hi->z : b.z;
    hi->x += 1.5f;
    hi->z += 1.5f;
    lo->x -= 1.5f;
    lo->z -= 1.5f;
}

f32 PolyShape::Radius(void) {
    f32 a = PSVECDotProduct(&this->hi, &this->hi);
    f32 b = PSVECDotProduct(&this->lo, &this->lo);
    return (f32)sqrt(b > a ? b : a);
}

// Sphere (and flat sphere 'FLSR') against the world: each point attached to the owner body
// (lifted 0.25), then the sphere itself; contacts go to DispatchSphereContact.
/* Helper name unproven: the radius a flat sphere shows to what is below it. */
static inline void SetFlatRadiusDown(FlatSphereShape* flat_sphere) {
    RVec3 down(0.0f, -1.0f, 0.0f);
    f32 k = (f32)__fabs(PSVECDotProduct(&down, &flat_sphere->frame->rot.y));
    flat_sphere->radius = flat_sphere->across + k * (flat_sphere->along - flat_sphere->across);
}

void PolyShape::Collide(u8* other) {
    RVec3 pt;
    switch (((FlatSphereShape*)other)->type) {
    case 'FLSR':
        SetFlatRadiusDown((FlatSphereShape*)other);
    case 'SPHR':
        break;
    default:
        return;
    }
    {
        RigidBody* owner = (RigidBody*)((FlatSphereShape*)other)->owner;
        if (owner) {
            Corner* corner = owner->contacts;
            if (corner) {
                for (; corner; corner = corner->next) {
                    RVec3* local_point = &corner->pos;
                    MulVecM(&pt, local_point, &owner->mtx.rot);
                    pt.x = pt.x + owner->mtx.pos.x;
                    pt.y = pt.y + owner->mtx.pos.y;
                    pt.z = pt.z + owner->mtx.pos.z;
                    pt.y += 0.25f;
                    RVec3 n1;
                    RVec3 hit1;
                    f32 depth1;
                    if (CollideSpherePolyhedron(&pt.x, (u32)this, &hit1.x, &depth1, &n1.x, RVec3(0.0f, 0.0f, 0.0f), 0.25f)) {
                        DispatchSphereContact((CollShape*)other, this, &hit1, &n1, 0, 0, depth1, 0.0f, 0.0f);
                    }
                }
            }
        }
        RVec3 n2;
        RVec3 hit2;
        f32 depth2;
        if (CollideSpherePolyhedron(&((SphereShape*)other)->world_center.x, (u32)this, &hit2.x, &depth2, &n2.x, RVec3(0.0f, 0.0f, 0.0f), ((SphereShape*)other)->radius)) {
            DispatchSphereContact((CollShape*)other, this, &hit2, &n2, 0, 0, depth2, 0.0f, 0.0f);
        }
    }
}


// Debug draw: a line from the frame origin along each of the volume's rays (direction * length, frame space).
void PolyShape::DrawDebug(void) {
    const f32* d = (const f32*)this->planes;
    u32 color = kRed;
    RVec3 o = this->frame->pos;
    RVec3 v;
    RVec3 w;
    for (int i = 0; i < this->n; d += 4, i++) {
        f32 len = d[3];
        v.x = d[0] * len;
        v.y = d[1] * len;
        v.z = d[2] * len;
        RMtx* f = this->frame;
        MulVecM(&w, &v, &f->rot);
        w.x = w.x + f->pos.x;
        w.y = w.y + f->pos.y;
        w.z = w.z + f->pos.z;
        DrawLineSegment(&o.x, &w.x, color, 0.3f);
    }
}

// Mesh resource (LoadPMesh): its vertices.
struct MeshRes {
    u8 pad0[0x8];
    RVec3* verts;  // offset 0x8
    s32 count;     // offset 0xC
};

// Mesh volume ('PMSH') from the named mesh: bounding box min (0x28) / max (0x34) over its vertices.
MeshShape::MeshShape(const RMtx* id, const char* name, CollVolume* owner) : CollShape(id, owner, 'PMSH', 1.0f, 1.0f) {
    MeshRes* m = (MeshRes*)LoadPMesh(name);
    this->mesh = (u8*)m;
    RVec3* mn = &this->min;
    RVec3* mx = &this->max;
    *mx = m->verts[0];
    *mn = *mx;
    for (int i = 1; i < ((MeshRes*)this->mesh)->count; i++) {
        *mn = VMin(*mn, ((MeshRes*)this->mesh)->verts[i]);
        *mx = VMax(*mx, ((MeshRes*)this->mesh)->verts[i]);
    }
}

MeshShape::MeshShape(u32 a, u32 b) : CollShape(a, b) {
    if (b) {
        this->mesh = (u8*)(this + 1);
        SwapPMesh((u8*)(this + 1));
    }
}

MeshShape::~MeshShape(void) {
    ReleasePMesh(this->mesh);
}

void MeshShape::Collide(u8* other) {
    if (((CollShape*)other)->type == 'GRUP') {
        ((CollShape*)other)->Collide((u8*)this);
    } else if (((CollShape*)other)->type == 'SPHR') {
        PlainRVec3 hits[64];  // plain storage: an array of the constructor type changes the registers
        int n = 64;
        u8* sph = other;
        f32 r = ((SphereShape*)sph)->radius;
        FindSphereMeshContacts(this->mesh, &((SphereShape*)sph)->world_center, (RVec3*)hits, &n, (u32)this->frame, 2.0f * r);
        for (int i = 0; i < n; i++) {
            SphereCollidePoint(sph, (u32)&hits[i], 0x6E, (u32)((u8*)this));
        }
    }
}

// Ray from + t*dir against the mesh volume, tested in the volume's frame; the hit normal is turned
// back into world space.
int MeshShape::IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* normal) {
    RVec3 local_origin;
    RVec3 local_direction;
    RVec3 local_normal;
    RMtx* f = this->frame;
    local_origin.x = from->x - f->pos.x;
    local_origin.y = from->y - f->pos.y;
    local_origin.z = from->z - f->pos.z;
    {
        f32 x = Dot3(local_origin.x, f->rot.x.x, local_origin.y, f->rot.x.y, local_origin.z, f->rot.x.z);
        f32 y = Dot3(local_origin.x, f->rot.y.x, local_origin.y, f->rot.y.y, local_origin.z, f->rot.y.z);
        f32 z = Dot3(local_origin.x, f->rot.z.x, local_origin.y, f->rot.z.y, local_origin.z, f->rot.z.z);
        local_origin.x = x;
        local_origin.y = y;
        local_origin.z = z;
    }
    MulVecT(&local_direction, dir, &this->frame->rot);
    if (RaycastPMesh(this->mesh, &local_origin, &local_direction, t, &local_normal)) {
        MulVecM(normal, &local_normal, &this->frame->rot);
        return 1;
    }
    return 0;
}

void MeshShape::GetBounds(RVec3* lo, RVec3* hi) const {
    *lo = this->min;
    *hi = this->max;
}

f32 MeshShape::Radius(void) {
    f32 a = PSVECDotProduct(&this->max, &this->max);
    f32 b = PSVECDotProduct(&this->min, &this->min);
    return (f32)sqrt(b > a ? b : a);
}

void MeshShape::DrawDebug(void) {
    DrawPMeshWireframe(this->mesh, (u32)this->frame); }

void NotifySolGroupRemoved(void* resource, void* user) {
    SolGroup* group = (SolGroup*)resource;
    for (int i = 0; i < group->count; i++) {
        NotifyStaticObjectRemoved((StaticCollObject*)group->items[i]);
    }
}

void ReleaseSolGroup(void* resource) { ReleaseResourceWithCallback(resource, NotifySolGroupRemoved, 0); }

void fn_801A4768(s32* p, s32 base);
void fn_801A4780(s32* p, s32 base);
void fn_801A4798(s32* p, s32 base);
void fn_801A47B0(s32* p, s32 base);

// Inline boundary supported by MWCC register allocation: objs expansion v83 is inside window 81.5..110.5; five helper-free forms miss (44-45 rows).
// Original helper structure and name unconfirmed.
static inline void SwapStaticObjectHeader(u8* l) {
    u8* objs = l + 0x4;
    SwapWord(l + 0x0);
    SwapWord(l + 0x8);
    SwapWord(objs);
    SwapWord(l + 0xC);
    SwapWord(l + 0x10);
    fn_801A4768((s32*)objs, (s32)l);
    fn_801A4780((s32*)(l + 0x10), (s32)l);
    fn_801A4798((s32*)(l + 0xC), (s32)l);
}

// Loads the static-object list resource ('SOBL'): on first load byte-swaps it, turns its offsets into
// pointers and sets up each object.
u8* LoadSolFile(const char* name) {
    u32 info;
    bool swapped = 0;
    u8* resource = (u8*)ResourceGet(name, 'SOBL', &info, 0, 0, &swapped);
    if (resource && swapped) {
        SwapStaticObjectHeader(resource);
        int i;
        for (i = 0; i < ((SolGroup*)resource)->count; i++) {
            SwapWord(&((SolGroup*)resource)->items[i]);
            fn_801A47B0((s32*)&((SolGroup*)resource)->items[i], (s32)resource);
        }
        for (i = 0; i < (s32)((SolGroup*)resource)->unk8; i++) {
            SwapHalf(&((SolGroup*)resource)->index[i]);
        }
        SwapQuadtreeNodeBytes((u8*)((SolGroup*)resource)->nodes, 0);
        for (i = 0; i < ((SolGroup*)resource)->count; i++) {
            u8* object_mem = (u8*)((SolGroup*)resource)->items[i];
            bool sw = swapped;
            u8* vol = object_mem + 0x4C;
            new (object_mem) StaticCollObject(sw, vol);
        }
        ((SolGroup*)resource)->release = (void (*)(SolGroup*))ReleaseSolGroup;
    }
    return resource;
}

void fn_801A4768(s32* p, s32 base) { RelocateOffset(p, base); }

void fn_801A4780(s32* p, s32 base) { RelocateOffset(p, base); }

void fn_801A4798(s32* p, s32 base) { RelocateOffset(p, base); }

void fn_801A47B0(s32* p, s32 base) { RelocateOffset(p, base); }

void EnableAllStaticColl(SolGroup* group) {
    for (int i = 0; i < group->count; i++) {
        group->items[i]->enabled = 1;
    }
}

void NotifySolGroupAdded(SolGroup* group) {
    if (group) {
        for (int i = 0; i < group->count; i++) {
            NotifyStaticObjectAdded((StaticCollObject*)group->items[i]);
        }
    }
}

struct OnMsg {
    u32 id;
    u8 on;
};

void SetStaticCollEnabled(StaticCollObject* obj, u32 enabled) {
    if (obj->enabled != enabled) {
        OnMsg m;
        m.id = obj->id;
        m.on = enabled;
        AppendPhysEvent(0xC, &m, 8);
        obj->enabled = enabled;
    }
}

void StaticCollObject::vf0C(void) {
    VE(this->vol)->v18("dyno", "unknown"); }


// Refreshes the attached volume and drops it (and the anchor) onto the ground.
void DropAttachedVolumeToGround(StaticCollObject* obj) {
    obj->enabled = 1;
    obj->shape->UpdatePosition();
    u8* o = (u8*)obj->shape;
    s32 type = ((CollShape*)o)->type;
    if (type == 'SPHR') {
        GetGroundHeightAt(((SphereShape*)o)->world_center.x, ((SphereShape*)o)->world_center.z, &((SphereShape*)o)->world_center.y, 0);
        GetGroundHeightAt(obj->pose.origin.x, obj->pose.origin.z, &obj->pose.origin.y, 0);
    }
    if (type == 'TUBE') {
        f32 dir = obj->pose.basis.z.y > 0.0f ? -1.0f : 1.0f;
        f32 len = ((TubeShape*)obj->shape)->half;
        f32 r = dir * len;
        f32 end[3];
        end[0] = obj->pose.origin.x + obj->pose.basis.z.x * r;
        end[1] = obj->pose.origin.y + obj->pose.basis.z.y * r;
        end[2] = obj->pose.origin.z + obj->pose.basis.z.z * r;
        GetGroundHeightAt(end[0], end[2], &obj->pose.origin.y, 0);
    }
}

void NotifyStaticObjectAdded(StaticCollObject* obj) {
    if (obj->vol) {
        NotifyListenersObjectAdded((u8*)obj);
    }
}

void NotifyStaticObjectRemoved(StaticCollObject* obj) {
    if (obj->vol) {
        NotifyListenersObjectRemoved((u8*)obj);
    }
}

void OnCarHitStaticObject(u8* p, const RVec3* contact_point, void* f, const RVec3* impulse) {
    if (((StaticCollObject*)p)->enabled) {
        HandleCarHitSObj(p, contact_point, f);
        if (((StaticCollObject*)p)->vol) {
            ProcessCarEvent(p, contact_point, f, impulse);
        }
    }
}

StaticCollObject::StaticCollObject(u32 a, u32 b, CollShape* s, const PlainValMatrix* f, ValueNode* node) {
    id = a;
    vol = (u8*)node;
    f34 = b;
    shape = s;
    pose = *f;
    s->SetData((u8*)this);
    DropAttachedVolumeToGround(this);
}

// Static object from file data (byte-swapped when `swap`); its collision volume is built in place at
// vol according to the volume's tag.
StaticCollObject::StaticCollObject(bool swap, u8* vol) {
    if (swap) {
        SwapWord(&this->f34);
        SwapWord(&this->id);
        f32* w = &this->pose.basis.x.x;
        for (int i = 0; i < 12; i++) {
            SwapWord(&w[i]);
        }
    }
    this->vol = 0;
    s32 tag = ((CollShape*)vol)->type;
    if (swap) {
        SwapWord(&tag);
    }
    switch (tag) {
    case 'BOX ':
        this->shape = new (vol) BoxShape((u32)this, swap);
        break;
    case 'SPHR':
        this->shape = new (vol) SphereShape((u32)this, swap);
        break;
    case 'TUBE':
        this->shape = new (vol) TubeShape((u32)this, swap);
        break;
    case 'RING':
        this->shape = new (vol) RingVol((u32)this, swap);
        break;
    case 'PMSH':
        this->shape = new (vol) MeshShape((u32)this, swap);
        break;
    default:
        this->shape = 0;
        break;
    }
    DropAttachedVolumeToGround(this);
}

void LoadTrackMesh(void) { gTrackCollisionMesh = LoadPMesh("track.msh"); }

void UnloadTrackMesh(void) {
    if (gTrackCollisionMesh) {
        ReleasePMesh(gTrackCollisionMesh);
        gTrackCollisionMesh = 0;
    }
}

int RaycastTrackMesh(const RVec3* from, const RVec3* dir, f32* t, RVec3* normal, s32* out) {
    if (gTrackCollisionMesh && RaycastPMesh(gTrackCollisionMesh, from, dir, t, normal)) {
        *out = 0x6E;
        return 1;
    }
    return 0;
}

// Provisional original ownership: out-of-line destructors in retail function order.
PolyShape::~PolyShape(void) {}
RingVol::~RingVol(void) {}
RagdollShape::~RagdollShape(void) {}
TubeShape::~TubeShape(void) {}
OffsetSphereShape::~OffsetSphereShape(void) {}
BoxSphereShape::~BoxSphereShape(void) {}
AttachedSphereShape::~AttachedSphereShape(void) {}
FlatSphereShape::~FlatSphereShape(void) {}

f32 SphereShape::Radius(void) {
    return this->radius; }

void SphereGroup::vf48(void) {
    this->last_update_frame = -1; }

f32 BoxShape::Radius(void) {
    return this->radius; }

f32 RagdollShape::Radius(void) {
    return this->radius; }

f32 RingVol::Radius(void) {
    return this->ring; }

int CollShape::IntersectRay(const RVec3*, const RVec3*, f32*, RVec3*) { return 0; }

// Provisional original ownership: out-of-line destructors in retail function order.
StaticCollObject::~StaticCollObject(void) {}

u32 StaticCollObject::GetVolume(void) {
    return (u32)this->vol; }

u8* StaticCollObject::GetPosition(void) {
    return (u8*)&this->pose.origin; }

u8 StaticCollObject::IsEnabled(void) {
    return this->enabled; }

void StaticCollObject::SetEnabled(u32 v) {
    SetStaticCollEnabled(this, v); }

void StaticCollObject::SetSurface(int surface) {
    if (shape) {
        shape->SetSurface(surface);
    }
}

s32 StaticCollObject::GetSurface(void) {
    if (shape) {
        return shape->surface;
    }
    return -1;
}

u32 StaticCollObject::vf24(void) {
    return this->f34; }

void StaticCollObject::vf28(u32 v) {
    this->f34 = v; }

u8 gSpringCarLiftEnabled = 1;  // read by springcar.cpp; last object of .sdata


}  // extern "C"

