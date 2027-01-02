// Collision contacts, in all modes and replays. Each unpaused tick (1/59.94 s; paused ticks skip it) physcol.cpp
// CollidePhobs pairs each active object with its neighbours and the enabled static objects (track.sol, trees, race
// walls, track objects), calling its shapes' Collide by the other's tag: SPHR sphere, TUBE capsule (trees, track.sol
// tubes), BOX, GRUP sphere group, PMSH mesh, RAGD shed panel. Then each body's CollideGround meets the height field
// (ground.cpp). A truck body (carbody.cpp; wheels: cardyn.cpp) is 12 spheres and a box: other spheres and tubes hit the
// box, and of two trucks the lighter one's spheres hit the heavier one's box; boxes and meshes hit the spheres; trees
// hit the box's edges as 0.75 m tubes. Wheels ride on meshes and ground-surface (0-7) boxes: a surface at a wheel point
// takes over the wheel's ground plane when 0.2 m or more above it, blending in from 0.2 m below (BlendCarContact). A
// contact (ResolveShapeContact; surface ids: surftype.cpp): 1002 (0x3EA), the race walls (world.cpp), only calls
// SpringCar::HitWall (springs the truck back); 1000 and up (pickups; 1003 (0x3EB), close-call volume, read only in
// Excite races) touch without a push; else a spring force and friction, and while closing an impulse that bounces 0.2
// under 20 mph (0 above). A body averages its impulses each tick. A truck over 15 mph whose closing impulse is 100 N s
// or more fells a fragile tree (116, 0x74), or any tree (115, 0x73) on turbo or in Crush. SI units (units.h); stiffness
// N per m of depth; skin = friction coefficient. Unused in the US game: track.msh (no file), RING, POLY and FLSR (no
// race builds one), cube chunks (BoxSphereShape), debug output; car-on-car scrape friction: worked out, never read.
// Talks to: physcol, rigid, carbody, masslist, springcar, collisionsound, ground, pmesh, treehit, soevent, carlisten.
#include "game/sphcoll.h"
#include "game/carlisten.h"
#include "game/mem.h"
#include "game/common.h"
#include "game/physics.h"
#include "game/gamemode.h"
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
#include "game/rvec.h"
#include "game/rigid.h"
#include "game/shapes.h"
#include "game/springcar.h"
#include "game/solgroup.h"
#include "game/corner.h"
#include <string.h>
#include "game/byteswap.h"
#include "game/fixedtable.h"
#include "game/collisionsound.h"

#define F32(p, o) (*(f32*)((u8*)(p) + (o)))

#include "game/mathutil.h"
#include "game/trailevent.h"
#include "game/vecmul.h"
#include "game/psys.h"
#include "game/units.h"
#include "game/carbody.h"
#include "game/treehit.h"
#include "game/masslist.h"
#include "game/vec3_inl.h"
#include "game/dbgdraw.h"
#include "game/floatops.h"
#include "game/soevent.h"

// Builds a vector from the smaller X, Y and Z components of the two inputs, comparing each axis separately.
static inline RVec3 VMin(const ValVec3& a, const ValVec3& b) {
    return RVec3(MinF(a.x, b.x), MinF(a.y, b.y), MinF(a.z, b.z));
}

// Builds a vector from the larger X, Y and Z components of the two inputs, comparing each axis separately.
static inline RVec3 VMax(const ValVec3& a, const ValVec3& b) {
    return RVec3(MaxF(a.x, b.x), MaxF(a.y, b.y), MaxF(a.z, b.z));
}

// Grows the box lo..hi to include point p.
static inline void GrowBounds(RVec3* lo, RVec3* hi, const RVec3& p) {
    lo->x = MinF(lo->x, p.x);
    lo->y = MinF(lo->y, p.y);
    lo->z = MinF(lo->z, p.z);
    hi->x = MaxF(hi->x, p.x);
    hi->y = MaxF(hi->y, p.y);
    hi->z = MaxF(hi->z, p.z);
}

int CollideSphereWithPoint(CollShape* shape, const RVec3* sphere_center, const RVec3* contact_point, int surface,
                           CollShape* other_shape, f32 sphere_radius);
int CollideSpheresAt(CollShape* shape, const RVec3* sphere_center, CollShape* other_shape, const RVec3* other_center,
                     CollShape* a, CollShape* b, f32 sphere_radius, f32 other_radius);
int CollideSphereCapsule(CollShape* shape, const RVec3* sphere_center, TubeShape* tube, f32 sphere_radius);
int IntersectRaySphere(const RVec3* from, const RVec3* dir, f32* t, RVec3* normal, const RVec3* sphere_center,
                       f32 sphere_radius);


void NotifySolGroupRemoved(void* resource, void* user);


PMesh* gTrackCollisionMesh;  // track collision mesh
u8 gRingVsBoxWarned;
u8 gRingVsRagdollWarned;

// One penetrated face or edge: push direction and depth.
struct PolyPush {
    RVec3 n;  // offset 0x0
    f32 d;    // offset 0xC
};

// Unused: only POLY volumes call it (see top). Sphere (sphere_center, sphere_radius, moving along vel) against a
// polyhedron: in its frame, the centre moves in along each face it is outside of (or within its speed along the normal)
// and out to the radius of each curve's axis it is closer than, each move weighted by its squared size over their sum;
// the moved point is the contact when it lies within the radius (depth = radius - distance, normal toward the centre).
int CollideSpherePolyhedron(const ValVec3* sphere_center, PolyShape* shape, RVec3* hit, f32* depth, RVec3* normal,
                            const RVec3& vel, f32 sphere_radius) {
    f32 d;
    f32 m;
    f32 dep;
    PolyPlane* plane;
    PolyCurve* curve;
    PolyPush* q;
    f32 t;
    f32 sum;
    const ValMatrix* g;
    f32 k;
    f32 a;
    const ValMatrix* f;
    int count;
    f32 pen;
    f32 sq;
    f32 inv;
    f = shape->frame;
    RVec3 local_center;
    InverseTransformPoint(&local_center, *sphere_center, f);
    RVec3 lo = shape->lo;
    RVec3 hi = shape->hi;
    if (local_center.x > hi.x + sphere_radius || local_center.y > hi.y + sphere_radius ||
        local_center.z > hi.z + sphere_radius || local_center.x < lo.x - sphere_radius ||
        local_center.y < lo.y - sphere_radius || local_center.z < lo.z - sphere_radius) {
        return 0;
    }
    RVec3 local_velocity;
    MulVecT(&local_velocity, &vel, &shape->frame->rot);
    sum = 0.0f;
    count = 0;
    PolyPush push[9];

    // Faces count motion in either direction along the normal, while rounded edges use distance alone
    plane = shape->planes;
    for (int i = 0; i < shape->n; plane++, i++) {
        a = AbsD(PSVECDotProduct(&local_velocity, &plane->n));
        f32 distance = PSVECDotProduct(&local_center, &plane->n) - plane->d;
        d = distance + a;
        if (d >= 0.001f) {
            sum += Sq(d);
            q = &push[count++];
            q->n = plane->n;
            q->d = d;
        }
    }
    curve = shape->curves;
    for (int i = 0; i < shape->num_curves; curve++, i++) {
        RVec3 dd;
        SubtractVec3(&dd, local_center, curve->center);
        t = -PSVECDotProduct(&dd, &curve->axis);
        dd.AddScaled(curve->axis, t);
        m = PSVECMag(&dd);
        pen = curve->radius - m;
        if (m > 0.01f && pen > 0.001f) {
            q = &push[count++];
            sum += Sq(pen);
            q->n.x = dd.x * (-1.0f / m);
            q->n.y = dd.y * (-1.0f / m);
            q->n.z = dd.z * (-1.0f / m);
            q->d = pen;
        }
    }
    if (count == 0) {
        return 0;
    }
    // Weight each push by its squared depth divided by the sum of squared depths
    inv = 1.0f / sum;
    RVec3 projected_center = local_center;
    q = push;
    for (; count > 0; count--, q++) {
        sq = q->d * q->d;
        k = -q->d * (inv * sq);
        projected_center.AddScaled(q->n, k);
    }
    RVec3 w;
    g = shape->frame;
    MulVecM(&w, &projected_center, &g->rot);
    AddVec3(&w, w, g->pos);
    RVec3 contact_delta;
    SubtractVec3(&contact_delta, w, *sphere_center);
    m = PSVECMag(&contact_delta);
    dep = sphere_radius - m;
    *depth = dep;
    if (dep > 0.0f) {
        *hit = w;
        k = -1.0f / m;
        ScaleVector(normal, contact_delta, k);
        return 1;
    }
    return 0;
}

// Friction force (N; ResolveShapeContact adds it to the spring force) at contact_point: -1000 x shape's sliding
// velocity relative to other_shape (m/s), capped at normal_force x the two shapes' mean skin (friction).
void ComputeFrictionImpulse(RVec3* out, const RVec3* contact_point, const RVec3* normal, CollShape* shape,
                            CollShape* other_shape, f32 normal_force) {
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
    SubtractVec3(&rel, shape_velocity, other_velocity);
    f32 d = PSVECDotProduct(normal, &rel);
    ScaleVector(&normal_velocity, *normal, d);
    SubtractVec3(&rel, rel, normal_velocity);
    ScaleVector(&f, rel, -1000.0f);
    f32 mag = PSVECMag(&f);
    f32 lim = 0.5f * normal_force * (shape->Skin() + other_shape->Skin());
    if (mag > lim) {
        f32 k = lim / mag;
        ScaleVector(&f, f, k);
    }
    *out = f;
}

// Calls SpringCar::HitWall with the wall shape for PCAR and ACAR volumes.
void NotifyCarHitWall(CollVolume* car, CollShape* wall) {
    u32 t = car->type;
    if (t == 'PCAR' || t == 'ACAR') {
        ((SpringCar*)car)->HitWall(wall);
    }
}

// Returns 1 when obj is not NULL and its type tag is 'ACAR', 'CAR ', 'NCAR' or 'PCAR', otherwise 0.
static inline int IsCarObj(const CollVolume* obj) {
    if (obj) {
        switch (obj->type) {
        case 'ACAR':
        case 'CAR ':
        case 'NCAR':
        case 'PCAR':
            return 1;
        }
    }
    return 0;
}

// Caps v at e, then raises it to at least -e. Used for the friction impulse and box coordinates.
static inline f32 ClampExt(f32 v, f32 e) {
    if (e < v) {
        v = e;
    }
    return MaxF(v, -e);
}


// 1 / m: a body's inverse mass, for the impulse denominators.
static inline f32 InvMass(f32 m) { return 1.0f / m; }

// Takes the dot product used in the normal and friction impulse denominators.
static inline f32 VDot(const RVec3* a, const RVec3* b) { return PSVECDotProduct(a, b); }

// One contact from DispatchSphereContact; normal points from other_shape toward shape. other_shape surface 1002: only
// HitWall. Either surface 1000+: a zero push to both, weight 0.001 (a car's touch also goes to the game mode). Else a
// spring force 0.5 x k, k = min(depth x the larger stiffness (x0.8 while parting), 222500 N), and friction up to the
// mean skin x k (not 0.5 k); while closing, an impulse with bounce 0.2 under 20 mph (0 above) plus friction up to the
// mean skin x it, tree felling, the hit effects. Between two bodies both act 95% of the way to each body's centre
// height (gap capped at 60 in). u, v: never read.
void ResolveShapeContact(CollShape* shape, CollShape* other_shape, const RVec3* contact_point, const RVec3* normal,
                         CollShape* a, CollShape* b, f32 penetration, f32 u, f32 v) {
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
    const ValMatrix* fp;
    const ValMatrix* fq;
    RigidBody* pb;
    RigidBody* qb;
    s32 shape_surface = shape->surface;
    s32 other_surface = other_shape->surface;
    fp = shape->frame;
    fq = other_shape->frame;
    pb = (RigidBody*)shape->owner;
    qb = (RigidBody*)other_shape->owner;
    // Handle wall-hit notification surface (0x3EA) and trigger-only surfaces (>= 1000).
    if (other_surface == 0x3EA) {
        NotifyCarHitWall(pb, other_shape);
        return;
    }
    if (other_surface >= 1000 && pb && IsCarObj(pb)) {
        GetGameMode()->OnCarHitVolume((CarBody*)pb, other_surface, other_shape);
    }
    if (other_surface >= 1000 || shape_surface >= 1000) {
        shape->OnHit(RVec3(0.0f, 0.0f, 0.0f), *contact_point, other_surface, qb);
        other_shape->OnHit(RVec3(0.0f, 0.0f, 0.0f), *contact_point, shape_surface, pb);
        other_shape->Push(shape, RVec3(0.0f, 0.0f, 0.0f), *contact_point, other_surface, contact_point, pb, 0.001f);
        shape->Push(other_shape, RVec3(0.0f, 0.0f, 0.0f), *contact_point, shape_surface, contact_point, qb, 0.001f);
        return;
    }
    // Compute contact points, relative velocity, and penetration spring plus friction force.
    pa = *contact_point;
    pq = *contact_point;
    if (pb && qb) {
        f32 ha = Clamp(shape->frame->pos.y - contact_point->y, -In(60.0f), In(60.0f));
        f32 hb = Clamp(other_shape->frame->pos.y - contact_point->y, -In(60.0f), In(60.0f));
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
    SubtractVec3(&rel, shape_velocity, other_velocity);
    f32 vn = PSVECDotProduct(&rel, normal);
    f32 st = MaxF(shape->Stiff(), other_shape->Stiff());
    if (vn > 0.0f) {
        st *= 0.8f;
    }
    f32 k = penetration * st;
    if (k > 222500.0f) {
        k = 222500.0f;
    }
    f32 kk = 0.5f * k;
    ScaleVector(&imp, *normal, kk);
    fr.x = 0.0f;
    fr.y = 0.0f;
    fr.z = 0.0f;
    ComputeFrictionImpulse(&fr, contact_point, normal, shape, other_shape, k);
    RVec3* rp = &rel;
    AddVec3(&imp, imp, fr);
    SubtractVec3(&ra, *contact_point, fp->pos);
    SubtractVec3(&rb, *contact_point, fq->pos);
    // Resolve closing normal impulse using both bodies' inverse mass and inertia.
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
        AddVec3(&tt, ta, tb);
        f32 ima = pb ? InvMass(pb->mass) : 0.0f;
        f32 imb = qb ? InvMass(qb->mass) : 0.0f;
        f32 e = 0.0f;
        if (-vn < Mph(20.0f)) {
            e = 0.2f;
        }
        f32 j = -(1.0f + e) * PSVECDotProduct(rp, normal) / (ima + imb + VDot(normal, &tt));
        ScaleVector(&J, *normal, j);
        // Add clamped tangential friction impulse along the sliding velocity.
        f32 mu = 0.5f * (shape->Skin() + other_shape->Skin());
        AddScaledVec3(&tv, rel, *normal, -vn);
        f32 tl = PSVECMag(&tv);
        if (tl > 0.05f) {
            f32 inv = 1.0f / MaxF(tl, 0.05f);
            ScaleVector(&tv, tv, inv);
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
            AddVec3(&tt2, ta2, tb2);
            f32 jt = -1.0f * PSVECDotProduct(rp, &tv) / (ima + imb + VDot(&tv, &tt2));
            jt = ClampExt(jt, FAbs(j * mu));
            AddScaledVec3(&J, J, tv, jt);
        }
        // Tree hits (0x73 = 115 "tree", 0x74 = 116 "tree_fragile"; surftype.cpp), then the impulses and hit effects.
        f32 w = 1.0f;
        if (pb && IsCarObj(pb) && (other_surface == 0x73 || other_surface == 0x74)) {
            int fast = ((CarBody*)pb)->destroys_trees || ((CarBody*)pb)->IsTurboOn();
            if ((fast || other_surface == 0x74) && PSVECDotProduct(&J, &J) >= 10000.0f &&
                ((CarBody*)pb)->speed > Mph(15.0f) && other_shape->GetData()) {
                CarBody* car = (CarBody*)pb;
                f32 sc = car->GetTreeHitImpulseScale();
                ScaleVector(&J, J, sc);
                SurfBody* tree = (SurfBody*)other_shape->GetData();
                int was = tree->IsEnabled();
                DestroyTree(tree, car->index);
                int now = tree->IsEnabled();
                if (was && !now) {
                    tree->SetEnabled(was);
                    ((StaticCollObject*)other_shape->data)->OnCarHit(contact_point, pb, &J);
                    tree->SetEnabled(now);
                }
            }
        }
        shape->Push(other_shape, J, pa, other_shape->surface, contact_point, qb, w);
        ScaleVector(&J, J, -1.0f);
        other_shape->Push(shape, J, pq, shape->surface, contact_point, pb, w);
        if (a) {
            ProcessCollisionResponse(a, b, *contact_point, J, *normal, other_shape->surface);
        } else {
            ProcessCollisionResponse(shape, other_shape, *contact_point, J, *normal, other_shape->surface);
        }
    }
    // Deliver continuous penetration-spring force to both shapes via OnHit.
    shape->OnHit(imp, pa, other_shape->surface, qb);
    ScaleVector(&imp, imp, -1.0f);
    other_shape->OnHit(imp, pq, shape->surface, pb);
}

// Returns the attached pointer as an integer. Tree hits test it for zero before treating it as a SurfBody.
UPtrInt CollShape::GetData(void) {
    return (UPtrInt)this->data; }

// Contact between shape and other_shape along normal; a shape without an owner (and no a) swaps the two and flips it.
// a, b: shapes to report the response as; null at every caller in the game.
void DispatchSphereContact(CollShape* shape, CollShape* other_shape, const RVec3* contact_point, const RVec3* normal,
                           CollShape* a, CollShape* b, f32 penetration, f32 u, f32 v) {
    if (shape->owner || a) {
        ResolveShapeContact(shape, other_shape, contact_point, normal, a, b, penetration, u, v);
    } else {
        RVec3 m;
        ScaleVector(&m, *normal, -1.0f);
        ResolveShapeContact(other_shape, shape, contact_point, &m, b, a, penetration, v, u);
    }
}

// Sphere (sphere_center, sphere_radius) of shape against one contact point: a spring push along the normal, then, if
// the point is moving inward, a bounce impulse along the same normal (CalculateContactImpulse, restitution 0.3). No
// friction is applied here.
int CollideSphereWithPoint(CollShape* shape, const RVec3* sphere_center, const RVec3* contact_point, int surface,
                           CollShape* other_shape, f32 sphere_radius) {
    RVec3 d;
    RVec3 n;
    RVec3 vel;
    RVec3 imp;
    RVec3 fr;
    SubtractVec3(&d, *sphere_center, *contact_point);
    f32 len = PSVECMag(&d);
    RigidBody* rb = (RigidBody*)shape->owner;
    if (len > 0.001f && len < sphere_radius) {
        f32 pen = sphere_radius - len;
        f32 inv = 1.0f / len;
        ScaleVector(&n, d, inv);
        rb->VelAt(&vel, contact_point);
        f32 k = pen * shape->Stiff();
        PSVECDotProduct(&vel, &n);
        ScaleVector(&imp, n, k);
        shape->OnHit(imp, *contact_point, surface, 0);
        f32 f = CalculateContactImpulse(&rb->mtx.pos, &vel, &rb->worldInvI, contact_point, &n, rb->mass, 0.3f);
        if (f > 0.0f) {
            ScaleVector(&fr, n, f);
            f32 w = MaxF(0.001f, pen);
            shape->Push(other_shape, fr, *contact_point, surface, 0, 0, w);
            ProcessCollisionResponse(shape, 0, *contact_point, fr, n, surface);
        }
        return 1;
    }
    return 0;
}

// Tests the sphere's world center against the point. A penetrating contact can report a hit and apply an impulse.
void SphereCollidePoint(SphereShape* sphere, const RVec3* contact_point, int surface, CollShape* other_shape) {
    CollideSphereWithPoint(sphere, &sphere->world_center, contact_point, surface, other_shape, sphere->radius);
}

// Sphere (sphere_center, sphere_radius) of shape against sphere (other_center, other_radius) of other_shape: reports
// the contact (normal's y weighted 0.2, so the push is mostly sideways) to the shape that has an owner.
// a, b: shapes to report the response as; null at every caller in the game.
int CollideSpheresAt(CollShape* shape, const RVec3* sphere_center, CollShape* other_shape, const RVec3* other_center,
                     CollShape* a, CollShape* b, f32 sphere_radius, f32 other_radius) {
    RVec3 dd;
    RVec3 n;
    RVec3 at;
    SubtractVec3(&dd, *sphere_center, *other_center);
    f32 radius_sum = sphere_radius + other_radius;
    int hit = 0;
    if (AbsFloat(dd.x) < radius_sum && FAbs(dd.z) < radius_sum && FAbs(dd.y) < radius_sum) {
        f32 dist = PSVECMag(&dd);
        if (!(FAbs(dist) <= FLT_EPSILON)) {
            f32 pen = other_radius + (-dist + sphere_radius);
            if (pen > 0.0f) {
                f32 inv = 1.0f / dist;
                ScaleVector(&n, dd, inv);
                n.y *= 0.2f;
                PSVECNormalize(&n, &n);
                f32 k = -0.5f * ((sphere_radius + dist) - other_radius);
                AddScaledVec3(&at, *sphere_center, n, k);
                if (shape->owner) {
                    DispatchSphereContact(shape, other_shape, &at, &n, a, b, pen, 0.0f, 0.0f);
                } else {
                    ScaleVector(&n, n, -1.0f);
                    DispatchSphereContact(other_shape, shape, &at, &n, a, b, pen, 0.0f, 0.0f);
                }
                hit = 1;
            }
        }
    }
    return hit;
}


// Sphere (sphere_center, sphere_radius) on the ground (track-mesh hits first: Unused, see top). Within the radius of
// the ground plane it gets a spring force (depth x stiffness), friction (sliding speed and slip, capped at that x
// skin), a torque damping its spin about the normal and a third of a stopping impulse, then the hit effects; slip,
// the sliding distance (at most 0.02 m), is cleared off the ground.
void CollShape::CollideSphereWithGround(const RVec3* sphere_center, RVec3* slip, f32 sphere_radius) {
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
    s32 surf;
    RigidBody* o = (RigidBody*)owner;
    // Resolve contacts against the track collision mesh before testing the heightfield ground.
    if (gTrackCollisionMesh) {
        n = 64;
        FindSphereMeshContacts(gTrackCollisionMesh, sphere_center, hits, &n, 0, sphere_radius);
        RVec3* h = hits;
        for (int i = 0; i < n; h++, i++) {
            CollideSphereWithPoint(this, sphere_center, h, 0x6E, 0, sphere_radius);
        }
    }
    // Project onto the ground plane, compute spring, slip friction, and spin damping, and apply impulse.
    if (ProjectPointToGround(o->hint, sphere_center, &pt, &nrm, &surf, sphere_radius)) {
        SubtractVec3(&dv, *sphere_center, pt);
        f32 depth = sphere_radius - PSVECDotProduct(&nrm, &dv);
        o->VelAt(&v, &pt);
        f32 k = depth * Stiff();
        f32 vn = PSVECDotProduct(&v, &nrm);
        ScaleVector(&imp, nrm, k);
        AddScaledVec3(&tangent_velocity, v, nrm, -vn);
        AddScaledVec3(slip, *slip, tangent_velocity, kFrameTime);
        f32 dm = PSVECMag(slip);
        if (dm > 0.02f) {
            f32 s = 0.02f / dm;
            ScaleVector(slip, *slip, s);
        }
        ScaleVector(&f, tangent_velocity, -75000.0f);
        f32 m = -2400.0f * o->Mass();
        AddScaledVec3(&f, f, *slip, m);
        f32 fm = PSVECMag(&f);
        f32 lim = k * Skin();
        lim = MaxF(lim, 0.02f);
        if (fm > lim) {
            f32 s = lim / fm;
            ScaleVector(&f, f, s);
        }
        AddVec3(&imp, imp, f);
        f32 w = -PSVECDotProduct(&o->avel, &nrm);
        w = 0.1f * (w * k);
        ScaleVector(&t, nrm, w);
        o->AddTorque(t);
        OnHit(imp, pt, surf, 0);
        f32 e = 0.33f * CalculateContactImpulse(&o->mtx.pos, &v, &o->worldInvI, &pt, &nrm, o->mass, 0.0f);
        if (e > 0.0f) {
            ScaleVector(&fr, nrm, e);
            f32 ww = MaxF(0.001f, depth);
            Push(0, fr, pt, surf, 0, 0, ww);
            ProcessCollisionResponse(this, 0, pt, fr, nrm, surf);
        }
    } else {
        slip->x = 0.0f;
        slip->y = 0.0f;
        slip->z = 0.0f;
    }
}

// a, b: shapes to report the response as; null at every caller in the game.
int CollideSphereSphere(SphereShape* sphere, SphereShape* other_sphere, CollShape* a, CollShape* b) {
    f32 s = other_sphere->radius;
    return CollideSpheresAt(sphere, &sphere->world_center, other_sphere, &other_sphere->world_center, a, b,
                            sphere->radius, s);
}

// Sphere (sphere_center, sphere_radius) against the side of tube: in tube space, within the half length and off
// the axis, a contact at the tube surface with the radial normal.
int CollideSphereTubeSide(CollShape* shape, const RVec3* sphere_center, TubeShape* tube, f32 sphere_radius) {
    const ValMatrix* f = tube->frame;
    RVec3 local_center;
    SubtractVec3(&local_center, *sphere_center, f->pos);
    f32 x = Dot3(local_center.x, f->rot.x.x, local_center.y, f->rot.x.y, local_center.z, f->rot.x.z);
    f32 y = Dot3(local_center.x, f->rot.y.x, local_center.y, f->rot.y.y, local_center.z, f->rot.y.z);
    f32 z = Dot3(local_center.x, f->rot.z.x, local_center.y, f->rot.z.y, local_center.z, f->rot.z.z);
    local_center.x = x;
    local_center.y = y;
    local_center.z = z;
    f32 len = tube->half;
    if (local_center.z < len && local_center.z > -len) {
        f32 dist = (f32)sqrt(Sq(local_center.x) + Sq(local_center.y));
        if (!(FAbs(dist) <= FLT_EPSILON)) {
            f32 R = tube->rad;
            sphere_radius += -dist + R;
            if (sphere_radius > 0.0f) {
                RVec3 cc;
                cc = *sphere_center;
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
                const ValMatrix* m = tube->frame;
                MulVecM(&w, &s, &m->rot);
                AddVec3(&w, w, m->pos);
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

// local_point = (world_point - box_frame origin) in the frame's axes.
static inline void ToBoxSpace(RVec3* local_point, const RVec3* world_point, const ValMatrix* box_frame) {
    f32 dx = world_point->x - box_frame->pos.x;
    f32 dy = world_point->y - box_frame->pos.y;
    f32 dz = world_point->z - box_frame->pos.z;
    local_point->x = Dot3(dx, box_frame->rot.x.x, dy, box_frame->rot.x.y, dz, box_frame->rot.x.z);
    local_point->y = Dot3(dx, box_frame->rot.y.x, dy, box_frame->rot.y.y, dz, box_frame->rot.y.z);
    local_point->z = Dot3(dx, box_frame->rot.z.x, dy, box_frame->rot.z.y, dz, box_frame->rot.z.z);
}

// Clamps box-space point l into the box of half extents ext.
static inline void ClampToBox(RVec3* local_point, const RVec3* ext) {
    local_point->x = Clamp(local_point->x, -ext->x, ext->x);
    local_point->y = Clamp(local_point->y, -ext->y, ext->y);
    local_point->z = Clamp(local_point->z, -ext->z, ext->z);
}

// collide_explicit_sphere_box: sphere (sphere_center, sphere_radius) against box (half extents box->half).
// The closest box point gives the compression, radius + 0.2 m - distance. For a centre in or very near the box
// (delta_length < 0.01), a box body moving at least 10 mph gives a contact normal along its velocity and 10 inches of
// compression. Its one caller passes debug 0 (the prints never run); the GamePanic branch is unreachable.
int collide_explicit_sphere_box(CollShape* shape, BoxShape* box, const RVec3* sphere_center, u32 debug,
                                f32 sphere_radius) {
    ValMatrix f = *box->GetFrame();
    const RVec3* ext = &box->half;
    RVec3 local_point;
    RVec3 contact_point;
    RVec3 d;
    InverseTransformPoint(&local_point, *sphere_center, &f);
    if (debug) {
        DebugPrint("cesb: cp1: %f, %f, %f R:(%f, %f, %f)", local_point.x, local_point.y, local_point.z, box->HalfX(),
                   box->HalfY(), box->HalfZ());
    }
    ClampToBox(&local_point, ext);
    MulVecM(&contact_point, &local_point, &f.rot);
    AddVec3(&contact_point, contact_point, f.pos);
    SubtractVec3(&d, contact_point, *sphere_center);
    f32 len = sqrt(PSVECDotProduct(&d, &d));
    sphere_radius = 0.2f + (-len + sphere_radius);
    // For a near-zero separation, the velocity fallback changes the normal but keeps the clamped point
    if (len < 0.01f) {
        if (debug) {
            DebugPrint("-collide_explicit_sphere_box: delta_length = %f", len);
        }
        RigidBody* rb = (RigidBody*)box->owner;
        if (rb) {
            ScaleVector(&d, rb->vel, -1.0f);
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
            // Unused: rb is null whenever this branch is tested.
            GamePanic("volume: explicit_sphere_box method: code should never get here");
            RVec3 v;
            rb->VelAt(&v, sphere_center);
            AddScaledVec3(&contact_point, *sphere_center, v, 1.5f * kFrameTime);
            InverseTransformPoint(&local_point, contact_point, &f);
            if (debug) {
                DebugPrint("cesb: cp1: %f, %f, %f R:(%f, %f, %f)", local_point.x, local_point.y, local_point.z,
                           box->HalfX(), box->HalfY(), box->HalfZ());
            }
            ClampToBox(&local_point, ext);
            RVec3 back;
            MulVecM(&back, &local_point, &f.rot);
            AddVec3(&back, back, f.pos);
            if (debug) {
                DebugPrint("backing up to %f, %f, %f", back.x, back.y, back.z);
            }
            SubtractVec3(&d, back, *sphere_center);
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
        ScaleVector(&n, d, k);
        if (debug) {
            DebugPrint("colliding! cylinder_box(%p, %p: %d)", shape, box, shape->surface);
            const ValMatrix* pf = shape->frame;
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

// Returns the box's frame pointer for contact, ray and position calculations.
const ValMatrix* BoxShape::GetFrame(void) const { return this->frame; }

// No effect: CollideSphereWithBox scales it into its u, v friction, which ResolveShapeContact never reads.
f32 gCarOnCarFriction = 0.8f;           // 0.8, car-on-car friction

// Clamps *v to [-extent, extent] and sets bit in *inside_mask only when
// *v was already within bounds.
static inline void Clip(f32* v, f32 extent, u32* inside_mask, u32 bit) {
    if (*v > extent) {
        *v = extent;
    } else if (*v < -extent) {
        *v = -extent;
    } else {
        *inside_mask |= bit;
    }
}

// Sphere against box (offset by `off` in its own frame): the contact is the sphere centre clamped into the box (x left
// open when `owner_in_box`, the owning body's centre in box space, is level with the box and the sphere is on its
// other x side); compression radius + 0.2 m - distance; no contact if that point is under 0.05 m from the centre. A
// centre inside on all 3 axes gets one only when moving toward the box centre at over 30 m/s, pushed back against that
// motion. The car-on-car scrape friction worked out here (gCarOnCarFriction x heading alignment) goes to u, v, which
// are never read. Returns 1 on a contact.
int CollideSphereWithBox(SphereShape* sphere, BoxShape* box, const RVec3* off, const RVec3* owner_in_box) {
    ValMatrix f;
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
    f32 t;
    f32 fr;
    f32 k;
    f32 comp;
    f32 fp;
    f32 fq;
    if (!off) {
        const ValVec3* qpos = &box->GetFrame()->pos;
        d2 = PSVECSquareDistance(&sphere->world_center, qpos);
    } else {
        const ValMatrix* m = box->GetFrame();
        MulVecM(&w, off, &m->rot);
        AddVec3(&w, w, m->pos);
        d2 = PSVECSquareDistance(&sphere->world_center, &w);
    }
    f32 rr = box->Rad() + sphere->Rad();
    if (d2 > Sq(rr)) {
        return 0;
    }
    f = *box->GetFrame();
    if (off) {
        MulVecM(&o, off, &f.rot);
        AddVec3(&f.pos, f.pos, o);
    }
    RigidBody* pb = (RigidBody*)sphere->owner;
    RigidBody* qb = (RigidBody*)box->owner;
    u32 caps;
    u32 in = 0;
    c.x = sphere->world_center.x;
    c.y = sphere->world_center.y;
    c.z = sphere->world_center.z;
    InverseTransformPoint(&local_point, c, &f);
    RVec3* p = &local_point;
    if (!owner_in_box || local_point.x * owner_in_box->x > 0.0f || FAbs(owner_in_box->y) > box->HalfY()) {
        Clip(&p->x, box->half.x, &in, 1);
    }
    Clip(&p->y, box->half.y, &in, 2);
    caps = box->linked_ends;
    if ((caps & 1) && local_point.z > box->HalfZ()) {
        return 0;
    }
    if ((caps & 2) && local_point.z < -box->half.z) {
        return 0;
    }
    Clip(&p->z, box->half.z, &in, 4);
    // Skipping the X test also rules out the velocity adjustment for an inside centre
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
        SubtractVec3(&relative_velocity, sphere_velocity, box_velocity);
        AddScaledVec3(&back, c, relative_velocity, 0.1f * kFrameTime);
        SubtractVec3(&dd, f.pos, c);
        if (PSVECDotProduct(&dd, &relative_velocity) > 0.001f) {
            ToBoxSpace(&local_point, &back, &f);
        }
    }
    MulVecM(&contact_point, &local_point, &f.rot);
    AddVec3(&contact_point, contact_point, f.pos);
    SubtractVec3(&d, contact_point, c);
    f32 len = sqrt(PSVECDotProduct(&d, &d));
    if (len < 0.05f) {
        return 0;
    }
    comp = 0.2f + (-len + sphere->Rad());
    fq = 0.0f;
    if (comp > 0.0f) {
        fp = 0.0f;
        k = -1.0f / len;
        ScaleVector(&n, d, k);
        // Bit 1 can enable friction only when the two shapes agree on bit 2
        if (qb && pb) {
            u32 qf = box->car_friction_flags;
            u32 pf = sphere->car_friction_flags;
            u32 mask = ((~(qf ^ pf) >> 2 & 1) ? 2 : 0) | 1;
            bool qa = (qf & mask) != 0;
            bool pa = (pf & mask) != 0;
            if ((qa && IsCarObj(pb)) || (pa && IsCarObj(qb))) {
                fr = gCarOnCarFriction;
                t = 2.8f * (PSVECDotProduct(&pb->mtx.rot.z, &qb->mtx.rot.z) - 0.5f);
                fr *= Clamp(t, 0.0f, 1.0f);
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
            ScaleVector(&n, n, -1.0f);
            DispatchSphereContact(box, sphere, &contact_point, &n, 0, 0, comp, fq, fp);
        }
        return 1;
    }
    return 0;
}

// Unused: no RING is built (see top). Sphere against ring (major radius 0x24, tube radius 0x28): in ring space,
// within the slab, the nearest point of the ring's centre circle gives the contact.
int CollideSphereRing(SphereShape* sphere, RingVol* ring) {
    RVec3 local_center;
    RVec3 a;
    RVec3 n;
    RVec3 w;
    RVec3 world_normal;
    const ValMatrix* f = ring->frame;
    InverseTransformPoint(&local_center, sphere->world_center, f);
    f32 sphere_radius = sphere->radius;
    f32 R = ring->inner;
    f32 ring_radius = ring->ring;
    if (local_center.z < sphere_radius + ring_radius && local_center.z > -(sphere_radius + ring_radius)) {
        f32 dist = (f32)sqrt(Sq(local_center.x) + Sq(local_center.y));
        f32 pen = (sphere_radius + ring_radius) - FAbs(dist - R);
        if (pen > 0.0f) {
            if (dist > R + ring_radius) {
                f32 k = (dist - sphere_radius) / dist;
                ScaleVector(&a, local_center, k);
            } else if (dist < R - ring_radius) {
                f32 k = (dist + sphere_radius) / dist;
                ScaleVector(&a, local_center, k);
            } else {
                a = local_center;
            }
            a.z = 0.0f;
            SubtractVec3(&n, local_center, a);
            PSVECNormalize(&n, &n);
            a.z = local_center.z;
            const ValMatrix* m = ring->frame;
            MulVecM(&w, &a, &m->rot);
            AddVec3(&w, w, m->pos);
            MulVecM(&world_normal, &n, &ring->frame->rot);
            DispatchSphereContact(sphere, ring, &w, &world_normal, 0, 0, pen, 0.0f, 0.0f);
            return 1;
        }
    }
    return 0;
}

// A hit on the cylindrical side of the capsule returns immediately. Otherwise the function tests both end
// spheres of radius rad, centered at the frame position plus and minus half the length along its z axis.
int CollideSphereCapsule(CollShape* shape, const RVec3* sphere_center, TubeShape* tube, f32 sphere_radius) {
    if (CollideSphereTubeSide(shape, sphere_center, tube, sphere_radius)) {
        return 1;
    }
    const ValMatrix* m = tube->frame;
    f32 h = tube->Half();
    RVec3 a;
    RVec3 b;
    RVec3 axis = m->rot.z;
    RVec3 org = m->pos;
    f32 rad = tube->Rad();
    AddScaledVec3(&a, org, axis, h);
    AddScaledVec3(&b, org, axis, -h);
    bool hit = false;
    hit |= CollideSpheresAt(shape, sphere_center, tube, &a, 0, 0, sphere_radius, rad);
    hit |= CollideSpheresAt(shape, sphere_center, tube, &b, 0, 0, sphere_radius, rad);
    return hit;
}

// Checks the tube side first and then both end spheres on a miss, using the sphere's world center and radius.
void SphereCollideTube(SphereShape* sphere, TubeShape* tube) {
    CollideSphereCapsule(sphere, &sphere->world_center, tube, sphere->radius);
}

// Unused (FLSR only, see top). Sets the flat sphere's radius for a target at contact_point: `across` when the target
// is level with it, moving to `along` as it lines up with the axis (frame y). Very close in, the larger of the two.
static inline void FlatRadius(FlatSphereShape* flat_sphere, const RVec3* contact_point) {
    const RVec3* c = contact_point;
    RVec3 d;
    f32 r;
    SubtractVec3(&d, *c, flat_sphere->world_center);
    f32 distance_squared = PSVECSquareDistance(c, &flat_sphere->world_center);
    if (distance_squared > 0.1f) {
        f32 inv = 1.0f / (f32)sqrt(distance_squared);
        ScaleVector(&d, d, inv);
        f32 k = FAbs(PSVECDotProduct(&d, &flat_sphere->frame->rot.y));
        r = Lerp(flat_sphere->across, flat_sphere->along, k);
    } else {
        r = MaxF(flat_sphere->across, flat_sphere->along);
    }
    flat_sphere->radius = r;
}

// Unused: no race builds an FLSR (see top). Sets flat_sphere's radius from how edge-on it is to sphere, then collides.
void CollideSphereFlatSphere(SphereShape* sphere, FlatSphereShape* flat_sphere) {
    FlatRadius(flat_sphere, &sphere->world_center);
    CollideSphereSphere(sphere, flat_sphere, 0, 0);
}

// Unused: no race builds an FLSR (see top). Sets flat_sphere's radius from how edge-on it is to tube, then collides.
void CollideTubeFlatSphere(TubeShape* tube, FlatSphereShape* flat_sphere) {
    const ValMatrix* f = tube->frame;
    FlatRadius(flat_sphere, &f->pos);
    SphereCollideTube(flat_sphere, tube);
}

// Unused: no race builds an FLSR (see top). Sets flat_sphere's radius from how edge-on it is to box, then collides.
void CollideFlatSphereBox(FlatSphereShape* flat_sphere, BoxShape* box, const RVec3* off, const RVec3* owner_in_box) {
    RVec3 c = box->GetPosition();
    FlatRadius(flat_sphere, &c);
    CollideSphereWithBox(flat_sphere, box, off, owner_in_box);
}

// Unused: no race builds an FLSR (see top). Sets both flat spheres' radii by how edge-on they are, then collides.
void CollideFlatSpheres(FlatSphereShape* flat_sphere, FlatSphereShape* other_flat_sphere) {
    FlatRadius(flat_sphere, &other_flat_sphere->world_center);
    FlatRadius(other_flat_sphere, &flat_sphere->world_center);
    CollideSphereSphere(flat_sphere, other_flat_sphere, 0, 0);
}

// Unused: no RING is built (see top). Sets the flat sphere's radius from how edge-on it is to the ring, then collides.
void CollideFlatSphereRing(FlatSphereShape* flat_sphere, RingVol* ring) {
    FlatRadius(flat_sphere, &ring->frame->pos);
    CollideSphereRing(flat_sphere, ring);
}

// Returns the determinant of the 3 by 3 matrix using the three components of m.x.
static inline f32 Det33(const Mat3& m) {
    return m.x.x * (m.y.y * m.z.z - m.y.z * m.z.y) + m.x.y * (m.y.z * m.z.x - m.y.x * m.z.z) +
           m.x.z * (m.y.x * m.z.y - m.y.y * m.z.x);
}

// Closest approach of the lines p0 + t*d0 and p1 + s*d1; 0 when they are parallel.
int ClosestApproachOfLines(const ValVec3* p0, const ValVec3* d0, const ValVec3* p1, const ValVec3* d1, f32* t, f32* s) {
    Mat3 m;
    RVec3 w;
    RVec3 n;
    SubtractVec3(&w, *p1, *p0);
    PSVECCrossProduct(d0, d1, &n);
    f32 nn = PSVECDotProduct(&n, &n);
    if (nn > 0.001f * 0.001f) {
        m.x.x = w.x;
        m.x.y = d1->x;
        m.x.z = n.x;
        m.y.x = w.y;
        m.y.y = d1->y;
        m.y.z = n.y;
        m.z.x = w.z;
        m.z.y = d1->z;
        m.z.z = n.z;
        *t = Det33(m) / nn;
        m.x.y = d0->x;
        m.y.y = d0->y;
        m.z.y = d0->z;
        *s = Det33(m) / nn;
        return 1;
    }
    return 0;
}

// tube against other_tube: closest points of the two axes (parameters clamped to the half lengths when
// `clamp`, else out-of-range is a miss); overlapping radii report one contact at the midpoint.
int CollideTubes(TubeShape* tube, TubeShape* other_tube, int clamp, CollShape* who) {
    Mat3 m;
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
    SubtractVec3(&d, cb, ca);
    PSVECCrossProduct(&da, &db, &n);
    f32 nn = PSVECDotProduct(&n, &n);
    f32 la = tube->half;
    f32 lb = other_tube->half;
    // For nearly parallel tubes, project the midpoint onto both axes. Otherwise solve for the closest pair.
    if (nn < 0.1f) {
        AddVec3(&mid, ca, cb);
        mid.x /= 2.0f;
        mid.y /= 2.0f;
        mid.z /= 2.0f;
        SubtractVec3(&w, mid, ca);
        s = PSVECDotProduct(&da, &w);
        SubtractVec3(&w, mid, cb);
        t = PSVECDotProduct(&db, &w);
    } else {
        if (!(FAbs(nn) <= FLT_EPSILON)) {
        m.x.x = d.x;
        m.x.y = db.x;
        m.x.z = n.x;
        m.y.x = d.y;
        m.y.y = db.y;
        m.y.z = n.y;
        m.z.x = d.z;
        m.z.y = db.z;
        m.z.z = n.z;
        s = Det33(m) / nn;
        m.x.y = da.x;
        m.y.y = da.y;
        m.z.y = da.z;
        t = Det33(m) / nn;
        } else {
            return 0;
        }
    }
    // Clamp parameters to segment half-lengths (or reject out-of-range hits when clamp is off).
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
    // Evaluate the closest points on both axes and emit a contact when radii overlap.
    AddScaledVec3(&pa, ca, da, s);
    AddScaledVec3(&pb, cb, db, t);
    SubtractVec3(&diff, pb, pa);
    f32 dist = PSVECMag(&diff);
    if (FAbs(dist) <= FLT_EPSILON) {
        return 0;
    }
    f32 rb = other_tube->rad;
    f32 ra = tube->rad;
    f32 pen = ra + rb - dist;
    if (pen < 0.0f) {
        return 0;
    }
    RVec3 at;
    AddVec3(&at, pa, pb);
    at.x /= 2.0f;
    at.y /= 2.0f;
    at.z /= 2.0f;
    RVec3 nrm;
    ScaleVector(&nrm, diff, -1.0f / dist);
    DispatchSphereContact(who ? who : tube, other_tube, &at, &nrm, 0, 0, pen, 0.0f, 0.0f);
    return 1;
}

// tube vs other_tube: the cylinders first, then tube's two end caps as spheres against other_tube's side.
int CollideTubeAndCaps(TubeShape* tube, TubeShape* other_tube) {
    bool hit = false;
    hit |= CollideTubes(tube, other_tube, 0, 0);
    if (hit) {
        return 1;
    }
    const ValMatrix* m = tube->frame;
    f32 h = tube->Half();
    RVec3 a;
    RVec3 b;
    RVec3 dir = m->rot.z;
    RVec3 mid = m->pos;
    f32 r = tube->Rad();
    AddScaledVec3(&a, mid, dir, h);
    AddScaledVec3(&b, mid, dir, -h);
    hit |= CollideSphereTubeSide(tube, &a, other_tube, r);
    hit |= CollideSphereTubeSide(tube, &b, other_tube, r);
    return hit;
}

// Capsule tube against capsule other_tube: bounding spheres, then the axis segments, then tube's end spheres.
int CollideCapsuleCapsule(TubeShape* tube, TubeShape* other_tube) {
    const ValMatrix* fq = other_tube->frame;
    const ValMatrix* fp = tube->frame;
    RVec3 d;
    SubtractVec3(&d, fp->pos, fq->pos);
    f32 rq = other_tube->Radius();
    f32 rp = tube->Radius();
    f32 r = rp + rq;
    f32 r2 = Sq(r);
    if (PSVECDotProduct(&d, &d) < r2) {
        bool hit = false;
        hit |= CollideTubeAndCaps(tube, other_tube);
        if (hit) {
            return 1;
        }
        const ValMatrix* m = tube->frame;
        f32 h = tube->Half();
        RVec3 a;
        RVec3 b;
        RVec3 axis = m->rot.z;
        RVec3 org = m->pos;
        f32 rad = tube->Rad();
        AddScaledVec3(&a, org, axis, h);
        AddScaledVec3(&b, org, axis, -h);
        hit |= CollideSphereCapsule(tube, &a, other_tube, rad);
        if (hit) {
            return 1;
        }
        hit |= CollideSphereCapsule(tube, &b, other_tube, rad);
        return hit;
    }
    return 0;
}

// Bounding radius (radius + half length); Rad() is the tube's own radius.
f32 TubeBase::Radius(void) {
    return this->rad + this->half; }

// Ray from + t*dir against the sphere (c, r): the nearer hit if it lies in [0, *t), with its normal.
int IntersectRaySphere(const RVec3* from, const RVec3* dir, f32* t, RVec3* normal, const RVec3* sphere_center,
                       f32 sphere_radius) {
    RVec3 m;
    SubtractVec3(&m, *from, *sphere_center);
    f32 b = 2.0f * PSVECDotProduct(&m, dir);
    f32 mm = PSVECDotProduct(&m, &m);
    f32 disc = Sq(b) - 4.0f * (mm - Sq(sphere_radius));
    if (disc > 1e-5f) {
        f32 t0 = 0.5f * (-b - (f32)sqrt(disc));
        if (t0 >= 0.0f && t0 < *t) {
            *t = t0;
            AddScaledVec3(normal, m, *dir, t0);
            f32 len = PSVECMag(normal);
            f32 k = 0.0001f;
            f32 inv = 1.0f / (MaxF(k, len));
            ScaleVector(normal, *normal, inv);
            return 1;
        }
    }
    return 0;
}

// Impulse magnitude (N s) for a contact at contact_point with normal on a body (centre of mass com, inverse inertia
// iinv, mass, restitution e) moving at v: -(1 + e) v.n / (1/mass + n.((iinv (r x n)) x r)), at most 100000; 0 if not
// moving into the contact.
f32 CalculateContactImpulse(const RVec3* com, const RVec3* contact_velocity, const Mat3* iinv,
                            const RVec3* contact_point, const RVec3* normal, f32 mass, f32 restitution) {
    RVec3 vel;
    vel = *contact_velocity;
    RVec3 r;
    SubtractVec3(&r, *contact_point, *com);
    ValVec3 nn = *normal;
    if (PSVECDotProduct(&vel, normal) < 0.0f) {
        ValVec3 un = nn;
        RVec3 rn;
        RVec3 t;
        RVec3 u;
        PSVECNormalize(&un, &un);
        PSVECCrossProduct(&r, &un, &rn);
        MulVecM(&t, &rn, iinv);
        PSVECCrossProduct(&t, &r, &u);
        f32 denom = 1.0f / mass + PSVECDotProduct(&un, &u);
        if (FAbs(denom) > 1e-7f) {
            f32 j = (-(1.0f + restitution) * PSVECDotProduct(&vel, &un)) / denom;
            f32 cap = 100000.0f;
            cap = MinF(cap, j);
            return cap;
        }
    }
    return 0.0f;
}

// Clips the ray parameter range [*tmin, *tmax] against the slab |o + t*d| <= r.
int ClipRayToSlab(f32* tmin, f32* tmax, f32 origin, f32 direction, f32 half_extent) {
    if (FAbs(direction) <= FLT_EPSILON) {
        if (origin < -half_extent || origin > half_extent) {
            return 0;
        }
        return 1;
    }
    f32 t2 = (-half_extent - origin) / direction;
    f32 t1 = (half_extent - origin) / direction;
    f32 lo = MinF(t2, t1);
    *tmin = *tmin > lo ? *tmin : lo;
    f32 hi = MaxF(t2, t1);
    *tmax = *tmax < hi ? *tmax : hi;
    if (*tmin > *tmax) {
        return 0;
    }
    return !(*tmax < 0.0f);
}

// Ray from + t*dir against the box (frame m, half sizes hx, hy, hz): slab test in box space; the entry
// distance replaces *t when nearer.
int IntersectRayBox(const RVec3* from, const RVec3* dir, f32* t, const ValMatrix* m, f32 half_x, f32 half_y,
                    f32 half_z) {
    RVec3 local_origin;
    RVec3 local_direction;
    f32 tmin;
    f32 tmax;
    SubtractVec3(&local_origin, *from, m->pos);
    f32 x = Dot3(local_origin.x, m->rot.x.x, local_origin.y, m->rot.x.y, local_origin.z, m->rot.x.z);
    f32 y = Dot3(local_origin.x, m->rot.y.x, local_origin.y, m->rot.y.y, local_origin.z, m->rot.y.z);
    f32 z = Dot3(local_origin.x, m->rot.z.x, local_origin.y, m->rot.z.y, local_origin.z, m->rot.z.z);
    local_origin.x = x;
    local_origin.y = y;
    local_origin.z = z;
    MulVecT(&local_direction, dir, &m->rot);
    tmin = -1e8f;
    tmax = 1e8f;
    if (ClipRayToSlab(&tmin, &tmax, local_origin.x, local_direction.x, half_x) &&
        ClipRayToSlab(&tmin, &tmax, local_origin.y, local_direction.y, half_y) &&
        ClipRayToSlab(&tmin, &tmax, local_origin.z, local_direction.z, half_z) && tmin < *t) {
        *t = tmin;
        return 1;
    }
    return 0;
}

// One box half-axis: direction and extent.
struct BoxAxis {
    ValVec3 dir;
    f32 ext;
};

// Scratch tube volume for box edges.
#ifdef __MWERKS__
u8 gBoxEdgeTube[0x30];
#else  // pointers make the shape larger on a 64-bit PC
u8 gBoxEdgeTube[sizeof(TubeShape)];
#endif

// tube (a tree trunk) against box's edges: the four edges along each of box's x and z axes are tested as tubes of
// radius 0.75 inset by that radius.
int CollideTubeBoxEdges(TubeShape* tube, BoxShape* box) {
    TubeShape* t;
    ValMatrix fr = *box->GetFrame();
    const f32 halfX = box->half.x;
    const f32 halfY = box->half.y;
    const f32 halfZ = box->half.z;
    bool hit = false;
    FixedTable<BoxAxis, 3> ax = {{{fr.rot.x, halfX}, {fr.rot.y, halfY}, {fr.rot.z, halfZ}}};
    int i;
    for (i = 0; i < 3; i++) {
        if (i == 1) {
            continue;
        }
        ValMatrix e;  // the edge: its two cross axes, its own axis (z) and its centre
        BoxAxis* aa = &ax[(i + 1) % 3];
        BoxAxis* ab = &ax[(i + 2) % 3];
        int j;
        BoxAxis& ai = ax[i];
        e.rot.z = ai.dir;
        e.rot.x.x = aa->dir.x;
        e.rot.x.y = aa->dir.y;
        e.rot.x.z = aa->dir.z;
        e.rot.y.x = ab->dir.x;
        e.rot.y.y = ab->dir.y;
        e.rot.y.z = ab->dir.z;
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
            t = new (gBoxEdgeTube) TubeShape(box->owner, &e, box->Stiff(),
                                             box->Skin(), 0.75f, ai.ext);
            hit |= CollideTubes(t, tube, 1, box);
        }
    }
    return hit;
}

// Tree trunk surfaces (surftype.cpp): 0x73 = 115 "tree", 0x74 = 116 "tree_fragile". They take the edge-tube test.
enum SphBodyType { SPH_TYPE_73 = 0x73, SPH_TYPE_74 = 0x74 };

// Tree trunks (0x73 or 0x74, above) go to CollideTubeBoxEdges. Any other is tested by collide_explicit_sphere_box
// as a sphere of its radius at the point of its axis nearest the box's centre (clamped to +-half from its centre).
int CollideTubeWithBox(TubeShape* tube, BoxShape* box) {
    if ((SphBodyType)tube->surface == SPH_TYPE_73 || (SphBodyType)tube->surface == SPH_TYPE_74) {
        return CollideTubeBoxEdges(tube, box);
    }
    ValMatrix oq;
    ValMatrix fp;
    RVec3 c;
    RVec3 d;
    oq = *box->GetFrame();
    fp = *tube->frame;
    c = fp.pos;
    SubtractVec3(&d, c, oq.pos);
    f32 nh;
    f32 h = tube->half;
    nh = -h;
    f32 s = -PSVECDotProduct(&fp.rot.z, &d);
    f32 v = Clamp(s, nh, h);
    AddScaledVec3(&c, c, fp.rot.z, v);
    return collide_explicit_sphere_box(tube, box, &c, 0, tube->rad);
}

// Capsule tube against box, with the centre offset kept for a debug view that is compiled out.
int CollideTubeBox(TubeShape* tube, BoxShape* box) {
    const ValMatrix* fq = box->GetFrame();
    const ValMatrix* fp = tube->frame;
    ValVec3 d;
    SubtractVec3(&d, fp->pos, fq->pos);
    bool hit = false;
    hit |= CollideTubeWithBox(tube, box);
    return hit;
}

// Byte-swaps the four 16-bit fields of quadtree node i; if its child is not 0, does the same for the 4 nodes
// starting at tree[child], recursively.
void SwapQuadtreeNodeBytes(QuadNode* tree, int i) {
#if !defined(__MWERKS__) && !defined(GAME_FILE_DATA_NEEDS_SWAP)
    return;  // PC: the little-endian quadtree is already native (see byteswap.h)
#endif
    QuadNode* n = tree + i;
    SwapHalf(&n->first);
    SwapHalf(&n->end);
    SwapHalf(&n->child);
    SwapHalf(&n->pad6);
    if (n->child) {
        for (int k = 0; k < 4; k++) {
            SwapQuadtreeNodeBytes(tree, n->child + k);
        }
    }
}

// Forwards the hit to the owning body when present, passing the force and contact point by address.
void CollShape::OnHit(const RVec3& force, const RVec3& contact_point, int kind, void* c) {
    if (owner) {
        Body()->OnHit(&force, &contact_point, kind, c);
    }
}

// Passes the push to the body if owned. Otherwise calls OnCarHit on the static object if data is set.
void CollShape::Push(void* by, const RVec3& impulse, const RVec3& at, int kind, const RVec3* at2, void* c, f32 weight) {
    if (owner) {
        Body()->Push(this, by, &impulse, &at, kind, at2, c, weight);
    } else if (data) {
        ((StaticCollObject*)data)->OnCarHit(&at, c, &impulse);
    }
}

// Forwards an impulse notice (RigidBody::Push records the shape) to the owner's slot 0x4C, RigidBody::OnImpulse,
// with the same arguments.
void CollShape::OnImpulse(const RVec3* impulse, const RVec3* contact_point, int kind, void* c, void* by) {
    if (owner) {
        Body()->OnImpulse(impulse, contact_point, kind, c, by);
    }
}

// Stores the data pointer and points the shape's frame at the supplied static collision object's pose.
void CollShape::SetData(u8* q) {
    this->data = q;
    this->SetFrame(&((StaticCollObject*)q)->pose);
}

// Keeps a pointer to the transform. SetData points the shape at the static object's own pose.
void CollShape::SetFrame(ValMatrix* p_v) {
    this->frame = p_v; }

// Collision volume base constructor from file data (byte-swapped when `swap`).
CollShape::CollShape(StaticCollObject* obj, u32 swap) {
    if (swap) {
        SwapWord(&this->type);
        SwapWord(&this->stiff);
        SwapWord(&this->skin);
        SwapWord(&this->surface);
        SwapWord(&this->car_friction_flags);
    }
    this->data = (u8*)obj;
    this->owner = 0;
    this->frame = &obj->pose;
}

// Unused: no shipped track.sol holds a sphere. Sphere volume constructor from file data (byte-swapped when `swap`).
SphereShape::SphereShape(StaticCollObject* obj, u32 swap) : CollShape(obj, swap) {
    if (swap) {
        SwapWord(&this->radius);
        SwapWords(&this->center, 3);
        if (this->surface == 0x3EB) {
            this->radius += 3.35f;
        }
    }
    this->in_water = 0;
    this->world_center.x = 0.0f;
    this->world_center.y = 0.0f;
    this->world_center.z = 0.0f;
    this->ground_slip.x = 0.0f;
    this->ground_slip.y = 0.0f;
    this->ground_slip.z = 0.0f;
    this->water_height = 0.0f;
}

// Adds the collision volume's offset to the supplied position in place.
void AddCollVolumeOffset(CollVolume* owner, RVec3* position) {
    AddVec3(position, *position, owner->offset);
}

// World centre = frame * local centre.
void SphereShape::UpdatePosition(void) {
    const ValMatrix* f = frame;
    MulVecM(&world_center, &center, &f->rot);
    AddVec3(&world_center, world_center, f->pos);
}

// Clears the sphere's water flag, ground slip vector and cached world
// center.
void SphereShape::Reset(void) {
    this->in_water = 0;
    this->ground_slip.x = 0.0f;
    this->ground_slip.y = 0.0f;
    this->ground_slip.z = 0.0f;
    this->world_center.x = 0.0f;
    this->world_center.y = 0.0f;
    this->world_center.z = 0.0f;
}

// Collides this sphere against `other` by its type tag.
void SphereShape::Collide(CollShape* other) {
    switch (other->type) {
    case 'RAGD':
        break;
    case 'FLSR':
        CollideSphereFlatSphere(this, (FlatSphereShape*)other);
        break;
    case 'SPHR':
        CollideSphereSphere(this, (SphereShape*)other, 0, 0);
        break;
    case 'TUBE':
        SphereCollideTube(this, (TubeShape*)other);
        break;
    case 'BOX ':
        CollideSphereWithBox(this, (BoxShape*)other, 0, 0);
        break;
    case 'GRUP':
        other->Collide(this);
        break;
    case 'RING':
        CollideSphereRing(this, (RingVol*)other);
        break;
    case 'POLY':
        other->Collide(this);
        break;
    case 'PMSH':
        other->Collide(this);
        break;
    default:
        GamePanic("Unsupported collision type: Sphere-%x", other->type);
        break;
    }
}

// Tests the track mesh if present. Ground projection updates slip on contact and limits its magnitude to 0.02.
void SphereShape::CollideGround(void) {
    CollideSphereWithGround(&world_center, &ground_slip, radius); }

// Tests the ray against the world sphere and updates t and the normal only for a nearer accepted hit.
int SphereShape::IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* normal) {
    return IntersectRaySphere(from, dir, t, normal, &this->world_center, this->radius);
}

// Writes the box around the sphere: lo is world_center minus radius and hi is world_center plus radius on each axis.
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
    AddScaledVec3(lo, c, e, -1.0f);
    AddScaledVec3(hi, c, e, 1.0f);
}

// Unused debug draw. Uses at least 0.2 for the radius at world_center. DrawDebugSphere ignores kRed.
void SphereShape::DrawDebug(void) {
    f32 r = this->radius;
    r = MaxF(r, 0.2f);
    DrawDebugSphere(&this->world_center, r, kRed);
}

// Unused: no race builds an FLSR (see top). Collides this flat sphere against `other` by its type tag.
void FlatSphereShape::Collide(CollShape* other) {
    switch (other->type) {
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
        other->Collide(this);
        break;
    case 'RING':
        CollideFlatSphereRing(this, (RingVol*)other);
        break;
    default: {
        char tag[5] = "fooo";
        *(s32*)tag = other->type;
        DebugPrint("flatsphere: Can't collide with type %s", tag);
        break;
    }
    }
}

// Unused ground contact hook for flattened spheres (no race builds one). It adds no contacts.
void FlatSphereShape::CollideGround(void) {}

// Nothing calls this, so the linker stripped it.
// This reconstruction forwards both arguments to SphereShape.
AttachedSphereShape::AttachedSphereShape(StaticCollObject* obj, u32 swap) : SphereShape(obj, swap) {}

// Re-centres the sphere on its attachment (offset by 0x58 / lift), then refreshes it.
void AttachedSphereShape::UpdatePosition(void) {
    f32 radius = this->radius;
    u8* m = this->attach;
    f32 attachmentHeight = F32(m, 0xC);
    ValVec3 t = *(ValVec3*)(m + 0x30);
    const RVec3& ownerOffset = this->owner->offset;
    // Express the attachment point relative to its owner's origin.
    t.x -= ownerOffset.x;
    t.y -= ownerOffset.y;
    t.z -= ownerOffset.z;
    // Apply the attachment lift and the sphere's actual lateral offset.
    t.y += 0.06f + radius + attachmentHeight;
    t.x += this->attachment_offset_x;
    this->center = t;
    if (this->owner) {
        AddCollVolumeOffset(this->owner, &this->center);
    }
    SphereShape::UpdatePosition();
}

// Projects impulse onto the plane of the frame's row 1 (the result feeds a debug view that is compiled out).
void AttachedSphereShape::OnImpulse(const RVec3* impulse, const RVec3* contact_point, int kind, void* ctx, void* by) {
    CollShape::OnImpulse(impulse, contact_point, kind, ctx, by);
    f32 d = -PSVECDotProduct(&this->frame->rot.y, impulse);
    const ValMatrix* f = this->frame;
    f32 x = impulse->x + f->rot.y.x * d;
    f32 y = impulse->y + f->rot.y.y * d;
    f32 z = impulse->z + f->rot.y.z * d;
    RVec3 c(x, y, z);
}

// Reuses the sphere ground test after attachment placement. No game code constructs this shape.
void AttachedSphereShape::CollideGround(void) {
    SphereShape::CollideGround(); }

// Unused: no chunk is a cube (see top). Box volume from full sizes hx, hy, hz (stored halved): its sphere's radius is
// half the largest size; a is the friction.
BoxSphereShape::BoxSphereShape(const ValMatrix* m, const RVec3* c, CollVolume* o, f32 k, f32 skin, f32 a, f32 hx,
                               f32 hy, f32 hz)
    : SphereShape(o, m, k, skin, 0.5f * MaxF(hx, MaxF(hy, hz)), *c) {
    friction = a;
    half.x = 0.5f * hx;
    half.y = 0.5f * hy;
    half.z = 0.5f * hz;
    for (int i = 0; i < 8; i++) {
        slip[i].x = 0.0f;
        slip[i].y = 0.0f;
        slip[i].z = 0.0f;
    }
}

// Unused: no chunk is a cube (see top). Resets the sphere and clears all eight slip vectors.
void BoxSphereShape::Reset(void) {
    SphereShape::Reset();
    for (int i = 0; i < 8; i++) {
        slip[i].x = 0.0f;
        slip[i].y = 0.0f;
        slip[i].z = 0.0f;
    }
}

// Unused: no chunk is a cube (see top); trucks in water: carbody.cpp CarBody::PreStep. Box (half extents at 0x58) on
// the ground: each of the eight corners below the ground gets a spring force (x0.2 while rising), clamped friction
// (its own slip at 0x64) and a stopping impulse. In water (surface 7) the box floats instead: buoyancy from the
// submerged depth on a bobbing water line, and drag.
void BoxSphereShape::CollideGround(void) {
    RigidBody* rb = Body();
    int i;
    RVec3 at;
    RVec3 pos;
    RVec3 nrm;
    RVec3 v;
    s32 surf;
    at.x = this->world_center.x;
    at.y = this->world_center.y;
    at.z = this->world_center.z;
    // Probe below the box center. Surface 7 selects water handling. Other hits test all eight corners.
    if (ProjectPointToGround(rb->hint, &at, &pos, &nrm, &surf, GetRadius() + 1.5f)) {
        if (surf == 7) {
            if (!this->in_water) {
                rb->VelAt(&v, &pos);
                CollisionSoundWaterEntry(this, &pos, &v);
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
                const ValMatrix* m = this->frame;
                MulVecM(&w, corners + i, &m->rot);
                AddVec3(&w, w, m->pos);
                pos.x = w.x;
                pos.z = w.z;
                pos.y = GetGroundHeightWithHint(rb->hint, w.x, w.z);
                SubtractVec3(&d, pos, w);
                f32 depth = PSVECDotProduct(&d, &nrm);
                RVec3* acc = &slip[i];
                // Limit friction from corner slip and velocity, then apply any positive normal impulse.
                if (depth > 0.0f) {
                    rb->VelAt(&vel, &w);
                    f32 vn = PSVECDotProduct(&vel, &nrm);
                    AddScaledVec3(&vt, vel, nrm, -vn);
                    AddScaledVec3(acc, *acc, vt, kFrameTime);
                    f32 am = PSVECMag(acc);
                    if (am > 0.02f) {
                        f32 s = 0.02f / am;
                        ScaleVector(acc, *acc, s);
                    }
                    f32 k = depth * this->stiff * (vn < 0.0f ? 1.0f : 0.2f);
                    ScaleVector(&imp, nrm, k);
                    f32 c = -3.0f * rb->mass;
                    ScaleVector(&f, vt, c);
                    f32 g = -30.0f * rb->Mass();
                    AddScaledVec3(&f, f, *acc, g);
                    f32 fm = PSVECMag(&f);
                    f32 lim = k * friction;
                    if (fm > lim) {
                        f32 s = lim / fm;
                        ScaleVector(&f, f, s);
                    }
                    AddVec3(&imp, imp, f);
                    OnHit(imp, w, surf, 0);
                    f32 b = CalculateContactImpulse(&rb->mtx.pos, &vel, &rb->worldInvI, &w, &nrm, rb->mass, 0.0f);
                    if (b > 0.0f) {
                        ScaleVector(&fr, nrm, b);
                        f32 ww = MaxF(0.001f, depth);
                        Push(0, fr, w, surf, 0, 0, ww);
                    }
                } else {
                    slip[i].x = 0.0f;
                    slip[i].y = 0.0f;
                    slip[i].z = 0.0f;
                }
            }
        }
    } else {
        for (i = 0; i < 8; i++) {
            slip[i].x = 0.0f;
            slip[i].y = 0.0f;
            slip[i].z = 0.0f;
        }
    }
    // Water drag (never runs: see above) has linear and quadratic terms. A sine wave varies the buoyancy depth.
    if (this->in_water) {
        RVec3 bv;
        RVec3 drag;
        RVec3 up;
        f32 sub = this->water_height - this->world_center.y + GetRadius();
        rb->VelAt(&bv, &this->world_center);
        f32 now = gPhysicsTime;
        f32 ph = fmod(this->world_center.x + (2.0f * M_PI) * now / 2.0f, 2.0f * M_PI);
        f32 s = sin(ph);
        sub += In(1.0f + s);
        if (sub > 0.0f) {
            f32 r = this->radius;
            f32 area = M_PI * Sq(r);
            f32 vol = 0.4f * ((4.0f / 3.0f * M_PI) * r * Sq(r));
            f32 speed = PSVECMag(&bv);
            f32 dk = -area * (500.0f + 10.0f * speed);
            ScaleVector(&drag, bv, dk);
            rb->AddForceAt(drag, this->world_center);
            f32 lift = 1000.0f + 0.1f * sub;
            sub = MinF(sub, 2.0f * GetRadius());
            up.y = kGravity * (lift * (vol * sub));
            up.x = 0.0f;
            up.z = 0.0f;
            rb->AddForceAt(up, this->world_center);
        } else {
            this->in_water = 0;
        }
    }
}

// Unused override. No OffsetSphereShape is built. CollShape forwards the hit to the body only if owned.
void OffsetSphereShape::OnHit(const RVec3& force, const RVec3& contact_point, int kind, void* c) {
    CollShape::OnHit(force, contact_point, kind, c);
}

// Runs the sphere reset, copies localOffset back to center and clears b78.
void OffsetSphereShape::Reset(void) {
    SphereShape::Reset();
    this->center.x = this->localOffset.x;
    this->center.y = this->localOffset.y;
    this->center.z = this->localOffset.z;
    this->b78 = 0;
}

// CarBody and Obstacle create an empty group with zero radii and extents.
SphereGroup::SphereGroup(const ValMatrix* a, CollVolume* b) : CollShape(a, b, 'GRUP', 0.0f, 0.0f) {
    this->base_radius = 0.0f;
    this->radius = 0.0f;
    this->box_half.x = this->box_half.y = this->box_half.z = 0.0f;
    this->count = 0;
    this->child = 0;
    this->last_update_frame = -1;
}

// Deletes the first count shapes in vols, then deletes the child box.
SphereGroup::~SphereGroup(void) {
    for (int i = 0; i < this->count; i++) {
        delete this->vols[i];
    }
    delete this->child;
}

// Refreshes the child box transform without moving the member spheres or changing their frame stamp.
void SphereGroup::UpdatePosition(void) {
    this->child->UpdatePosition(); }

// Collision, ground and ray tests update the group's spheres once per physics frame unless reset.
void SphereGroup::Update(void) {
    if (gPhysicsFrame != last_update_frame) {
        last_update_frame = gPhysicsFrame;
        for (int i = 0; i < count; i++) {
            vols[i]->UpdatePosition();
        }
    }
}

// Writes the box around the group: lo is the frame position minus radius, hi the frame position plus radius, per axis.
void SphereGroup::GetBounds(RVec3* lo, RVec3* hi) const {
    RVec3 c;
    RVec3 e;
    f32 r = this->radius;
    const ValMatrix* frame = this->frame;
    e.x = r;
    e.y = r;
    e.z = r;
    c.x = frame->pos.x;
    c.y = frame->pos.y;
    c.z = frame->pos.z;
    AddScaledVec3(lo, c, e, -1.0f);
    AddScaledVec3(hi, c, e, 1.0f);
}

void AddSphereToGroup(CollShape* shape, SphereShape* sphere);

// Adds a sphere part (radius r) at c to the group.
void AddSpherePart(CollShape* grp, const RVec3& center, const RVec3&, f32 sphere_radius, f32 stiffness, f32 skin, f32,
                   f32) {
    SphereShape* sphere =
        new ("SphereGroupPart") SphereShape(grp->owner, grp->frame, stiffness, skin, sphere_radius, center);
    AddSphereToGroup(grp, sphere);
}

// Appends sphere at index count (in vols, its center and radius in parts), gives it the group's surface, raises
// radius and base_radius to 0.5f + (length of its center + its radius) when larger, and increments count.
void AddSphereToGroup(CollShape* shape, SphereShape* sphere) {
    SphereGroup* group = (SphereGroup*)shape;
    group->vols[group->count] = sphere;
    SpherePart* e = &group->parts[group->count];
    e->center.Set(sphere->center);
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

// Sets the group's child box and saves its three half extents for subsequent scaling.
void SetSphereGroupBox(CollShape* grp, OrientedBoxShape* box) {
    ((SphereGroup*)grp)->child = box;
    ((SphereGroup*)grp)->box_half.x = box->half.x;
    ((SphereGroup*)grp)->box_half.y = box->half.y;
    ((SphereGroup*)grp)->box_half.z = box->half.z;
}

// Returns the squared distance between two points by taking the dot product of their difference with itself.
static inline f32 DistSq(const RVec3* a, const RVec3* b) {
    RVec3 d;
    SubtractVec3(&d, *a, *b);
    return PSVECDotProduct(&d, &d);
}

// d = group's frame centre relative to box's centre.
static inline void FromBoxCentre(RVec3* d, SphereGroup* group, BoxShape* box) {
    RVec3 c = box->GetPosition();
    const ValMatrix* fp = group->frame;
    SubtractVec3(d, fp->pos, c);
}

// Reads a sphere group's rigid body mass so a lighter group can hand the collision to the heavier one.
static inline f32 GroupBodyMass(const CollVolume* body) { return ((const RigidBody*)body)->mass; }
// If both groups have owners and group's owner has less mass, hands over to other_group->Collide(group); else, if
// the frame positions are closer than the summed radii, collides each sphere of other_group with the box group->child.
static inline void HitGroup(SphereGroup* group, SphereGroup* other_group) {
    CollVolume* pb;
    CollVolume* qb = other_group->owner;
    if (qb && (pb = group->owner) != 0 && GroupBodyMass(pb) < GroupBodyMass(qb)) {
        other_group->Collide(group);
        return;
    }
    f32 dd = DistSq(&group->frame->pos, &other_group->frame->pos);
    f32 r = group->radius + other_group->radius;
    if (dd < Sq(r)) {
        other_group->Update();
        for (int i = 0; i < other_group->count; i++) {
            CollideSphereWithBox((SphereShape*)other_group->vols[i], group->child, 0, 0);
        }
    }
}

// Collides a sphere group against another shape by that shape's type tag: a group (HitGroup: the lighter one's members
// against the heavier one's box; equal masses: the other's against this one's), a box (each member, then a car's
// wheels clamped onto a box of surface 0-7), a sphere or tube (against this group's box), a ragdoll (its own test), a
// ring (each member), a polygon volume or mesh (each member, then a car's wheels against it). Wheel hits go to
// BlendCarContact.
void SphereGroup::Collide(CollShape* other) {
    s32 type = other->type;
    // Dispatch against another sphere group or an oriented box (including car wheel contacts).
    if (type == 'GRUP') {
        HitGroup(this, (SphereGroup*)other);
    } else if (type == 'BOX ') {
        RVec3 d;
        FromBoxCentre(&d, this, (BoxShape*)other);
        f32 xDistance = AbsD(PSVECDotProduct(&d, &other->frame->rot.x));
        f32 xExtent = ((BoxShape*)other)->half.x;
        f32 xLimit = this->radius + xExtent;
        if (!(xDistance < xLimit)) {
            return;
        }
        f32 zDistance = AbsD(PSVECDotProduct(&d, &other->frame->rot.z));
        f32 zExtent = ((BoxShape*)other)->half.z;
        f32 zLimit = this->radius + zExtent;
        if (zDistance < zLimit) {
            RigidBody* pb;
            const ValMatrix* f = other->frame;
            pb = (RigidBody*)this->owner;
            RVec3 l;
            SubtractVec3(&l, pb->mtx.pos, f->pos);
            f32 x = Dot3(l.x, f->rot.x.x, l.y, f->rot.x.y, l.z, f->rot.x.z);
            f32 y = Dot3(l.x, f->rot.y.x, l.y, f->rot.y.y, l.z, f->rot.y.z);
            f32 z = Dot3(l.x, f->rot.z.x, l.y, f->rot.z.y, l.z, f->rot.z.z);
            l.x = x;
            l.y = y;
            l.z = z;
            Update();
            for (int i = 0; i < this->count; i++) {
                CollideSphereWithBox((SphereShape*)this->vols[i], (BoxShape*)other, 0, &l);
            }
            // On box surfaces below 8, point the contact normal from the nearest box point to the wheel
            CarBody* car;
            if (other->surface < 8 && IsCarObj(car = (CarBody*)this->owner)) {
                int id = car->index;
                for (int w = 0; w < 4; w++) {
                    ValVec3 wp;
                    RVec3 bl;
                    RVec3 bw;
                    RVec3 n;
                    GetMassListWheelPos(id, w, &wp);
                    const ValMatrix* m = other->frame;
                    SubtractVec3(&bl, wp, m->pos);
                    f32 bx = Dot3(bl.x, m->rot.x.x, bl.y, m->rot.x.y, bl.z, m->rot.x.z);
                    f32 by = Dot3(bl.x, m->rot.y.x, bl.y, m->rot.y.y, bl.z, m->rot.y.z);
                    f32 bz = Dot3(bl.x, m->rot.z.x, bl.y, m->rot.z.y, bl.z, m->rot.z.z);
                    bl.x = bx;
                    bl.y = by;
                    bl.z = bz;
                    f32 ex = ((BoxShape*)other)->half.x;
                    f32 ey = ((BoxShape*)other)->half.y;
                    f32 ez = ((BoxShape*)other)->half.z;
                    bl.x = ClampExt(bl.x, ex);
                    bl.y = ClampExt(bl.y, ey);
                    bl.z = ClampExt(bl.z, ez);
                    m = other->frame;
                    MulVecM(&bw, &bl, &m->rot);
                    AddVec3(&bw, bw, m->pos);
                    SubtractVec3(&n, wp, bw);
                    f32 len = PSVECMag(&n);
                    if (len > 0.01f) {
                        f32 inv = 1.0f / len;
                        ScaleVector(&n, n, inv);
                        BlendCarContact(id, w, &bw, &n);
                    }
                }
            }
        }
    } else if (type == 'SPHR' || type == 'FLSR') {
        // A sphere or a flat sphere (tubes, rings and ragdolls have their own branches below).
        RVec3 c = this->child->centre;
        CollVolume* pb = this->owner;
        if (pb) {
            AddVec3(&c, c, pb->offset);
        }
        if (other->type == 'SPHR') {
            CollideSphereWithBox((SphereShape*)other, this->child, &c, 0);
        } else {
            CollideFlatSphereBox((FlatSphereShape*)other, this->child, &c, 0);
        }
    } else if (type == 'TUBE') {
        CollideTubeBox((TubeShape*)other, this->child);
    } else if (type == 'RING') {
        Update();
        for (int i = 0; i < this->count; i++) {
            CollideSphereRing((SphereShape*)this->vols[i], (RingVol*)other);
        }
    } else if (type == 'RAGD') {
        other->Collide(this);
    } else if (type == 'POLY') {
        // Unused: no POLY is built (see top). Member spheres and car wheels against a convex polyhedron.
        int id;
        CarBody* car;
        Update();
        for (int i = 0; i < this->count; i++) {
            other->Collide(this->vols[i]);
        }
        car = (CarBody*)this->owner;
        if (IsCarObj(car)) {
            id = car->index;
            for (int w = 0; w < 4; w++) {
                ValVec3 wp;
                RVec3 n;
                RVec3 hit;
                RVec3 vel;
                f32 depth;
                GetMassListWheelPos(id, w, &wp);
                ScaleVector(&vel, car->mtx.rot.x, 0.3048f);
                if (CollideSpherePolyhedron(&wp, (PolyShape*)other, &hit, &depth, &n, vel, 1.0f)) {
                    BlendCarContact(id, w, &hit, &n);
                }
            }
        }
    } else if (type == 'PMSH') {
        CarBody* car;
        Update();
        for (int i = 0; i < this->count; i++) {
            other->Collide(this->vols[i]);
        }
        // Center each mesh probe 1.1 units up the car's local Y axis from the wheel
        car = (CarBody*)this->owner;
        if (IsCarObj(car)) {
            int id = car->index;
            for (int w = 0; w < 4; w++) {
                RVec3 hits[64];
                ValVec3 wp;
                GetMassListWheelPos(id, w, &wp);
                ValVec3 c = wp;
                AddScaledVec3(&c, c, car->mtx.rot.y, 1.1f);
                int n = 64;
                FindSphereMeshContacts(((MeshShape*)other)->mesh, &c, hits, &n, other->frame, 2.0f);
                for (int k = 0; k < n; k++) {
                    RVec3* h = &hits[k];
                    RVec3 d;
                    SubtractVec3(&d, c, *h);
                    f32 len = PSVECMag(&d);
                    if (len > 0.001f) {
                        f32 inv = 1.0f / len;
                        ScaleVector(&d, d, inv);
                        BlendCarContact(id, w, h, &d);
                    }
                }
            }
        }
    }
}

// Ground pass for the sphere group: each member collides with the ground. Then (Unused: no track.msh, see top), with a
// track mesh loaded and a car owner, each of its 4 wheel points (raised 1 along the car's up axis) is tested against
// the mesh as a sphere of radius 2, and every hit goes to BlendCarContact.
void SphereGroup::CollideGround(void) {
    RVec3 hits[64];
    ValVec3 wp;
    CarBody* car;
    Update();
    for (int i = 0; i < this->count; i++) {
        this->vols[i]->CollideGround();
    }
    if (gTrackCollisionMesh) {
        car = (CarBody*)this->owner;
        if (IsCarObj(car)) {
            int id = car->index;
            for (int w = 0; w < 4; w++) {
                GetMassListWheelPos(id, w, &wp);
                ValVec3 c = wp;
                AddScaledVec3(&c, c, car->mtx.rot.y, 1.0f);
                int n = 64;
                FindSphereMeshContacts(gTrackCollisionMesh, &c, hits, &n, 0, 2.0f);
                for (int k = 0; k < n; k++) {
                    RVec3* h = &hits[k];
                    RVec3 d;
                    SubtractVec3(&d, c, *h);
                    f32 len = PSVECMag(&d);
                    if (len > 0.001f) {
                        f32 inv = 1.0f / len;
                        ScaleVector(&d, d, inv);
                        BlendCarContact(id, w, h, &d);
                    }
                }
            }
        }
    }
}

// Sweeps a ray against the group: a cheap slab test on the bounding sphere, then each member.
int SphereGroup::IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* out) {
    const RVec3& c = this->frame->pos;
    RVec3 d;
    SubtractVec3(&d, c, *from);
    f32 proj = PSVECDotProduct(&d, dir);
    f32 rad = this->radius;
    if (proj >= -rad && proj < *t + rad) {
        Update();
        int hit = 0;
        for (int i = 0; i < this->count; i++) {
            SphereShape* sphere = (SphereShape*)this->vols[i];
            if (IntersectRaySphere(from, dir, t, out, &sphere->world_center, sphere->radius)) {
                hit = 1;
            }
        }
        return hit;
    }
    return 0;
}

// Resets the first count shapes in vols and sets the cached position update frame to -1.
void SphereGroup::Reset(void) {
    for (int i = 0; i < this->count; i++) {
        this->vols[i]->Reset();
    }
    this->last_update_frame = -1;
}

// Sets the car friction flags on the group, its box and each volume.
void SphereGroup::SetCarFrictionFlags(u32 v) {
    this->car_friction_flags = v;
    this->child->SetCarFrictionFlags(v);
    for (int i = 0; i < this->count; i++) {
        this->vols[i]->SetCarFrictionFlags(v);
    }
}

// Stores the mask passed down by the car's sphere group for the box versus sphere friction test.
void CollShape::SetCarFrictionFlags(u32 v) {
    this->car_friction_flags = v; }

// Sets the group's surface and passes it to the child box and each volume.
void SphereGroup::SetSurface(int v) {
    this->surface = v;
    this->child->SetSurface(v);
    for (int i = 0; i < this->count; i++) {
        this->vols[i]->SetSurface(v);
    }
}

// Unused: nothing calls DrawDebug. Calls it on the child box without a null check, then on each shape in vols.
void SphereGroup::DrawDebug(void) {
    this->child->DrawDebug();
    for (int i = 0; i < this->count; i++) {
        this->vols[i]->DrawDebug();
    }
}

// Scales the group and its members by s.
void SphereGroup::Scale(f32 s) {
    radius = base_radius * s;
    for (int i = 0; i < count; i++) {
        SpherePart* e = &parts[i];
        RVec3 t;
        ScaleVector(&t, e->center, s);
        ((SphereShape*)vols[i])->center = t;
        ((SphereShape*)vols[i])->radius = e->radius * s;
    }
    f32 x = box_half.x * s;
    f32 y = box_half.y * s;
    f32 z = box_half.z * s;
    BoxShape* b = child;
    b->half.x = x;
    b->half.y = y;
    b->half.z = z;
}

// When swap is set, the tube byte-swaps its radius and half-length,
// then adds 3.35 to the radius only for surface 0x3EB.
TubeBase::TubeBase(StaticCollObject* obj, u32 swap) : CollShape(obj, swap) {
    if (swap) {
        SwapWord(&this->rad);
        SwapWord(&this->half);
        if (this->surface == 0x3EB) {
            this->rad += 3.35f;
        }
    }
}

// Test the ray where it comes closest to the tube's axis, clamping only the point on the axis to the tube.
// Skip nearly parallel lines. Count a hit only inside the radius and strictly between the start and the limit.
// On a hit, shorten the limit to that closest approach and give the caller the normal from the axis point.
int TubeBase::IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* n) {
    RVec3 hit;
    RVec3 on;
    f32 tr = 0.0f;
    f32 s = 0.0f;
    const ValMatrix* m = this->frame;
    const ValVec3* axis = &m->rot.z;
    const ValVec3* org = &m->pos;
    if (ClosestApproachOfLines(from, dir, &m->pos, &m->rot.z, &tr, &s)) {
        s = Clamp(s, -this->half, this->half);
        if (tr > 0.0f && tr < *t) {
            AddScaledVec3(&hit, *from, *dir, tr);
            AddScaledVec3(&on, *org, *axis, s);
            f32 d2 = PSVECSquareDistance(&hit, &on);
            f32 r = this->rad;
            if (d2 < Sq(r)) {
                SubtractVec3(n, hit, on);
                f32 len = PSVECMag(n);
                f32 k = 0.001f;
                f32 inv = 1.0f / (MaxF(k, len));
                ScaleVector(n, *n, inv);
                *t = tr;
                return 1;
            }
        }
    }
    return 0;
}

// Unused: nothing calls DrawDebug. Debug-draws the tube as a capsule.
void TubeBase::DrawDebug(void) {
    ValVec3 mid = this->frame->pos;
    ValVec3 dir = this->frame->rot.z;
    ValVec3 a;
    ValVec3 b;
    AddScaledVec3(&a, mid, dir, this->half);
    AddScaledVec3(&b, mid, dir, -this->half);
    DrawLineSegment(&a, &b, 0x40FFFF00, 2.0f * this->rad);
}

// Builds a tube in place from a track.sol record, leaving the radius and half-length conversion to TubeBase.
TubeShape::TubeShape(StaticCollObject* obj, u32 swap) : TubeBase(obj, swap) {}

// Axis-aligned bounds of the volume: both axis end points (org +- axis * k), widened by k.
void TubeShape::GetBounds(RVec3* lo, RVec3* hi) const {
    const ValMatrix* m = this->frame;
    f32 k = Rad();
    RVec3 org = m->pos;
    RVec3 axis = m->rot.z;
    RVec3 a;
    RVec3 b;
    AddScaledVec3(&a, org, axis, k);
    AddScaledVec3(&b, org, axis, -k);
    *lo = VMin(RVec3(a.x - k, a.y - k, a.z - k), RVec3(b.x - k, b.y - k, b.z - k));
    *hi = VMax(RVec3(a.x + k, a.y + k, a.z + k), RVec3(b.x + k, b.y + k, b.z + k));
}

// Collides this tube against `other` by its type tag.
void TubeShape::Collide(CollShape* other) {
    switch (other->type) {
    case 'RAGD':
    case 'POLY':
    case 'RING':
        break;
    case 'FLSR':
        CollideTubeFlatSphere(this, (FlatSphereShape*)other);
        break;
    case 'SPHR':
        SphereCollideTube((SphereShape*)other, this);
        break;
    case 'BOX ':
        CollideTubeBox(this, (BoxShape*)other);
        break;
    case 'TUBE':
        CollideCapsuleCapsule(this, (TubeShape*)other);
        break;
    case 'GRUP':
        CollideTubeBox(this, ((SphereGroup*)other)->child);
        break;
    default:
        DebugPrint("Unsupported collision type: Tube-%x", other->type);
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
    AddScaledVec3(&a, mid, dir, h);
    AddScaledVec3(&b, mid, dir, -h);
    f32 r = this->rad;
    zero.Set(0.0f, 0.0f, 0.0f);
    CollideSphereWithGround(&a, &zero, r);
    CollideSphereWithGround(&b, &zero, r);
}

// Unused: nothing calls DrawDebug. Draws the debug frame scaled to (rad, rad, half): colour 0x40FFFF00 when surface
// is below 1000, else 0x4000FF80.
void TubeShape::DrawDebug(void) {
    if (this->surface < 1000) {
        f32 x = this->rad;
        f32 z = this->half;
        ScaleAndDrawDebugFrame(this->frame, x, x, z, 0x40FFFF00);
    } else {
        f32 x = this->rad;
        f32 z = this->half;
        ScaleAndDrawDebugFrame(this->frame, x, x, z, 0x4000FF80);
    }
}

// Constructs a box collision shape from static data, byte-swapping half
// extents, radius and linked_ends when swap is set.
BoxShape::BoxShape(StaticCollObject* obj, u32 swap) : CollShape(obj, swap) {
    if (swap) {
        SwapWord(&this->half.x);
        SwapWord(&this->half.y);
        SwapWord(&this->half.z);
        SwapWord(&this->radius);
        SwapWord(&this->linked_ends);
    }
}

// Dispatches on the other shape's type: 'FLSR' goes to CollideFlatSphereBox, 'SPHR' to CollideSphereWithBox, 'TUBE' to
// CollideTubeBox and 'GRUP' to other->Collide(this); other types do nothing.
void BoxShape::Collide(CollShape* other) {
    switch (other->type) {
    case 'FLSR':
        CollideFlatSphereBox((FlatSphereShape*)other, this, 0, 0);
        break;
    case 'SPHR':
        CollideSphereWithBox((SphereShape*)other, this, 0, 0);
        break;
    case 'TUBE':
        CollideTubeBox((TubeShape*)other, this);
        break;
    case 'GRUP':
        other->Collide(this);
        break;
    }
}

// The normal is always up, (0, 1, 0), whatever face the ray hits.
int BoxShape::IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* n) {
    if (IntersectRayBox(from, dir, t, this->GetFrame(), this->HalfX(), this->HalfY(), this->HalfZ())) {
        n->Set(0.0f, 1.0f, 0.0f);
        return 1;
    }
    return 0;
}

// Returns a copy of the box frame's position.
RVec3 BoxShape::GetPosition(void) {
    const ValMatrix* o = GetFrame();
    return o->pos;
}

// Axis-aligned bounds of the box: its 8 corners (+-hx, +-hy, +-hz) through the volume's frame.
void BoxShape::GetBounds(RVec3* lo, RVec3* hi) const {
    RVec3 corners[8] = {
        RVec3(half.x, half.y, half.z),   RVec3(-half.x, half.y, half.z),
        RVec3(half.x, -half.y, half.z),  RVec3(-half.x, -half.y, half.z),
        RVec3(half.x, half.y, -half.z),  RVec3(-half.x, half.y, -half.z),
        RVec3(half.x, -half.y, -half.z), RVec3(-half.x, -half.y, -half.z),
    };
    RVec3 w;
    *lo = GetFrame()->pos;
    *hi = GetFrame()->pos;
    for (int i = 0; i < 8; i++) {
        const ValMatrix* m = GetFrame();
        MulVecM(&w, &corners[i], &m->rot);
        AddVec3(&w, w, m->pos);
        GrowBounds(lo, hi, w);
    }
}

// Unused debug draw. Scales a copy of the frame by the box half extents and draws it in color 0x50000000.
void BoxShape::DrawDebug(void) {
    ValMatrix x = *this->GetFrame();
    ScaleAndDrawDebugFrame(&x, this->HalfX(), this->HalfY(), this->HalfZ(), 0x50000000);
}

// Passes each half size minus 0.2 to BoxShape and copies c into centre.
OrientedBoxShape::OrientedBoxShape(const ValMatrix* a, const RVec3& c, CollVolume* b, f32 s0, f32 s1, f32 hx, f32 hy,
                                   f32 hz)
    : BoxShape(b, a, s0, s1, hx - 0.2f, hy - 0.2f, hz - 0.2f) {
    this->centre.x = c.x;
    this->centre.y = c.y;
    this->centre.z = c.z;
}

// Takes the frame's rotation (0x44), then the world centre (0x68) = frame * local centre (0x38).
void OrientedBoxShape::UpdatePosition(void) {
    const ValMatrix* f = this->frame;
    this->pose.rot = f->rot;
    MulVecM(&this->pose.pos, &this->centre, &f->rot);
    AddVec3(&this->pose.pos, this->pose.pos, f->pos);
}

// Creates a RAGD shape for the supplied particle system and radius, initially selecting all particles.
RagdollShape::RagdollShape(const ValMatrix* frame, PSys* strip, CollVolume* owner, f32 r)
    : CollShape(frame, owner, 'RAGD', 1.0f, 1.0f) {
    this->particle_system = strip;
    SetParams(r, 0, -1);
}

// Stores the radius and particle range for the sphere-group box push. The end is exclusive and -1 means all remaining.
void RagdollShape::SetParams(f32 r, u32 a, u32 b) {
    radius = r;
    first_particle = a;
    particle_end = b;
}

// Writes the box around the ragdoll: lo is the frame position minus radius and hi is the frame position plus radius.
void RagdollShape::GetBounds(RVec3* lo, RVec3* hi) const {
    f32 r = this->radius;
    const ValMatrix* o = this->frame;
    RVec3 e;
    e.x = 1.0f;
    e.y = 1.0f;
    e.z = 1.0f;
    AddScaledVec3(lo, o->pos, e, -r);
    AddScaledVec3(hi, o->pos, e, r);
}


// Moves frame x by c, given in its own axes.
static inline void Shift(ValMatrix* x, const RVec3* c) {
    RVec3 w;
    MulVecM(&w, c, &x->rot);
    AddVec3(&x->pos, x->pos, w);
}

// When a loose truck panel comes within reach of a box or a sphere group's box, try to push its free
// corners out. Account for the box's movement but ignore its spin. Only for a sphere group, and only
// if the combined push has squared length greater than 10, send the contact point and push to the
// collision sound and effects checks.
// Unused: against a polyhedron, would move each overlapping corner out by its overlap. No polyhedron is built.
void RagdollShape::Collide(CollShape* other) {
    if (other->type == 'GRUP') {
        f32 dd = DistSq(&this->frame->pos, &other->frame->pos);
        f32 r = this->radius + other->Radius();
        if (dd < Sq(r)) {
            OrientedBoxShape* box = ((SphereGroup*)other)->child;
            RVec3 c = box->centre;
            RVec3 vel;
            vel.x = 0.0f;
            vel.y = 0.0f;
            vel.z = 0.0f;
            RVec3 spin;
            spin.x = 0.0f;
            spin.y = 0.0f;
            spin.z = 0.0f;
            ValMatrix x;
            RigidBody* body = (RigidBody*)other->owner;
            if (body) {
                vel = body->vel;
                spin = body->avel;
                AddVec3(&c, c, body->offset);
            }
            // Only the group requests contact outputs and sends a collision response when squared push exceeds 10.
            x = *box->GetPose();
            Shift(&x, &c);
            RVec3 at;
            RVec3 push;
            this->particle_system->PushFromBox(&x, box->HalfSize(), vel, spin, this->first_particle,
                                               this->particle_end, &at, &push);
            if (PSVECDotProduct(&push, &push) > 10.0f) {
                ProcessCollisionResponse(other, 0, at, push, RVec3(0.0f, 1.0f, 0.0f), this->surface);
            }
        }
    } else if (other->type == 'BOX ') {
        f32 dd = DistSq(&this->frame->pos, &(((BoxShape*)other)->GetFrame())->pos);
        f32 r = this->radius + ((BoxShape*)other)->Rad();
        if (dd < Sq(r)) {
            RVec3 vel;
            vel.x = 0.0f;
            vel.y = 0.0f;
            vel.z = 0.0f;
            RVec3 spin;
            spin.x = 0.0f;
            spin.y = 0.0f;
            spin.z = 0.0f;
            RigidBody* body = (RigidBody*)other->owner;
            if (body) {
                vel = body->vel;
                spin = body->avel;
            }
            this->particle_system->PushFromBox(((BoxShape*)other)->GetFrame(), ((BoxShape*)other)->HalfSize(), vel,
                                               spin, 0, -1, 0, 0);
        }
    } else if (other->type == 'POLY') {
        // Unused: no POLY is built. Each particle as a sphere of radius 0.25 against the polyhedron, moved by depth.
        s32 n = 0;
        RVec3* pts;
        RVec3* old;
        this->particle_system->GetParticles(&n, &pts, &old);
        for (int i = 0; i < n; i++) {
            RVec3 hit;
            f32 depth;
            RVec3 dir;
            if (CollideSpherePolyhedron(&pts[i], (PolyShape*)other, &hit, &depth, &dir, RVec3(0.0f, 0.0f, 0.0f),
                                        0.25f)) {
                AddScaledVec3(&pts[i], pts[i], dir, depth);
            }
        }
    }
}

// Exposes the box pose by address. Ragdoll contact shifts a copy and leaves the stored transform intact.
ValMatrix* OrientedBoxShape::GetPose(void) {
    return &this->pose; }

// Returns the cached group bound, grown to cover each sphere's center distance plus its radius and a 0.5 margin.
f32 SphereGroup::Radius(void) {
    return this->radius; }

// Unused debug hook for a sphere at the ragdoll frame origin with the configured radius, independent of the strip.
void RagdollShape::DrawDebug(void) {
    DrawDebugSphere(&this->frame->pos, this->radius, kRed); }

// Unused: no track.sol holds a ring. Constructs the static ring shape and byte-swaps inner and ring when swap is set.
RingVol::RingVol(StaticCollObject* obj, u32 swap) : CollShape(obj, swap) {
    if (swap) {
        SwapWord(&this->inner);
        SwapWord(&this->ring);
    }
}

// Unused: no RING is built (see top). Collides this ring against `other` by its type tag.
void RingVol::Collide(CollShape* other) {
    switch (other->type) {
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
        GamePanic("Unsupported collision type: Ring-%x", other->type);
        break;
    }
}

// Unused ring ground contact hook. It adds no contacts.
void RingVol::CollideGround(void) {}

// Unused: no RING is built. Axis-aligned bounds: the 8 corners of the local box (+-(r + h), +-(r + h), +-h) through
// the frame.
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
        const ValMatrix* m = this->frame;
        MulVecM(&w, &corners[i], &m->rot);
        AddVec3(&w, w, m->pos);
        GrowBounds(lo, hi, w);
    }
}

// Unused debug bound at the frame origin with radius inner plus ring. US obstacles omit this volume.
void RingVol::DrawDebug(void) {
    DrawDebugSphere(&this->frame->pos, this->inner + this->ring, kRed); }

// Unused: no obstacle is a polyhedra (see top). Obstacle::Init supplies the planes and bounds directly for this shape.
// It starts with no curves.
PolyShape::PolyShape(const ValMatrix* a, const PolyPlane* planes, s32 n, const RVec3* lo, const RVec3* hi, f32 f1,
                     f32 f2)
    : CollShape(a, (CollVolume*)0, 'POLY', f1, f2) {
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

// Unused: no track object is a polyhedra (see top). Polyhedron volume ('POLY') from the named table: extents, then
// its "plane" (n, k) and "curve" (center, axis, radius) entries.
PolyShape::PolyShape(const ValMatrix* id, const char* name, f32 s0, f32 s1) : CollShape(id, 0, 'POLY', s0, s1) {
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
    for (i = 0; (n = t->GetChild(i)) != 0; i++) {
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

// Unused: no POLY is built. The box spanned by the moved min and max corners only, padded by 1.5 in x and z.
void PolyShape::GetBounds(RVec3* lo, RVec3* hi) const {
    RVec3 pts[2];  // the two corners
    TransformPointByMtx(&pts[0], this->lo, this->frame);
    TransformPointByMtx(&pts[1], this->hi, this->frame);
    *lo = *hi = pts[0];
    for (u32 i = 1; i < ARRAY_SIZE(pts); i++) {
        GrowBounds(lo, hi, pts[i]);
    }
    hi->x += 1.5f;
    hi->z += 1.5f;
    lo->x -= 1.5f;
    lo->z -= 1.5f;
}

// Unused: no POLY is built. Returns the greater distance from the origin to the stored lo and hi vectors.
f32 PolyShape::Radius(void) {
    return (f32)sqrt(MaxF(PSVECDotProduct(&this->lo, &this->lo), PSVECDotProduct(&this->hi, &this->hi)));
}

/* Unused (only the dead PolyShape::Collide calls it). The radius a flat sphere shows to what is below it. */
static inline void SetFlatRadiusDown(FlatSphereShape* flat_sphere) {
    RVec3 down(0.0f, -1.0f, 0.0f);
    f32 k = FAbs(PSVECDotProduct(&down, &flat_sphere->frame->rot.y));
    flat_sphere->radius = Lerp(flat_sphere->across, flat_sphere->along, k);
}

// Unused: no POLY is built (see top). Takes spheres only ('SPHR', or 'FLSR' after setting its radius for facing down).
// Tests each contact corner of the owner body (if any), in world space lifted 0.25, as a sphere of 0.25, then the
// sphere itself, against this volume; each hit goes to DispatchSphereContact.
void PolyShape::Collide(CollShape* other) {
    RVec3 pt;
    switch (other->type) {
    case 'FLSR':
        SetFlatRadiusDown((FlatSphereShape*)other);
    case 'SPHR':
        break;
    default:
        return;
    }
    RigidBody* owner = (RigidBody*)other->owner;
    if (owner) {
        Corner* corner = owner->contacts;
        if (corner) {
            for (; corner; corner = corner->next) {
                RVec3* local_point = &corner->pos;
                MulVecM(&pt, local_point, &owner->mtx.rot);
                AddVec3(&pt, pt, owner->mtx.pos);
                pt.y += 0.25f;
                RVec3 n1;
                RVec3 hit1;
                f32 depth1;
                if (CollideSpherePolyhedron(&pt, this, &hit1, &depth1, &n1, RVec3(0.0f, 0.0f, 0.0f), 0.25f)) {
                    DispatchSphereContact(other, this, &hit1, &n1, 0, 0, depth1, 0.0f, 0.0f);
                }
            }
        }
    }
    RVec3 n2;
    RVec3 hit2;
    f32 depth2;
    if (CollideSpherePolyhedron(&((SphereShape*)other)->world_center, this, &hit2, &depth2, &n2,
                                RVec3(0.0f, 0.0f, 0.0f), ((SphereShape*)other)->radius)) {
        DispatchSphereContact(other, this, &hit2, &n2, 0, 0, depth2, 0.0f, 0.0f);
    }
}

// Unused: nothing calls DrawDebug. A line from the frame origin to the foot of each face plane (normal * distance).
void PolyShape::DrawDebug(void) {
    u32 color = kRed;
    RVec3 o = this->frame->pos;
    RVec3 v;
    RVec3 w;
    for (int i = 0; i < this->n; i++) {
        const PolyPlane* p = &this->planes[i];
        ScaleVector(&v, p->n, p->d);
        const ValMatrix* f = this->frame;
        MulVecM(&w, &v, &f->rot);
        AddVec3(&w, w, f->pos);
        DrawLineSegment(&o, &w, color, 0.3f);
    }
}

// Mesh volume ('PMSH') from the named mesh: bounding box min (0x28) / max (0x34) over its vertices.
MeshShape::MeshShape(const ValMatrix* id, const char* name, CollVolume* owner)
    : CollShape(id, owner, 'PMSH', 1.0f, 1.0f) {
    this->mesh = LoadPMesh(name);
    RVec3* mn = &this->min;
    RVec3* mx = &this->max;
    *mx = this->mesh->verts[0];
    *mn = *mx;
    for (int i = 1; i < this->mesh->numVerts; i++) {
        *mn = VMin(*mn, this->mesh->verts[i]);
        *mx = VMax(*mx, this->mesh->verts[i]);
    }
}

// With swap set, points mesh just past this shape and calls SwapPMesh on the embedded data.
MeshShape::MeshShape(StaticCollObject* obj, u32 swap) : CollShape(obj, swap) {
    if (swap) {
        this->mesh = (PMesh*)(this + 1);
        SwapPMesh(this->mesh);
    }
}

// Calls ReleasePMesh on mesh. The named constructor loads it, while swapped static shapes use embedded data.
MeshShape::~MeshShape(void) {
    ReleasePMesh(this->mesh);
}

// 'GRUP' goes to other->Collide(this); for 'SPHR' it finds up to 64 mesh contacts near the sphere (range 2.0f * radius)
// and calls SphereCollidePoint on each with 0x6E and this shape; other types do nothing.
void MeshShape::Collide(CollShape* other) {
    if (other->type == 'GRUP') {
        other->Collide(this);
    } else if (other->type == 'SPHR') {
        RVec3 hits[64];
        int n = 64;
        SphereShape* sph = (SphereShape*)other;
        f32 r = sph->radius;
        FindSphereMeshContacts(this->mesh, &sph->world_center, hits, &n, this->frame, 2.0f * r);
        for (int i = 0; i < n; i++) {
            SphereCollidePoint(sph, &hits[i], 0x6E, this);
        }
    }
}

// Ray from + t*dir against the mesh volume, tested in the volume's frame; the hit normal is turned
// back into world space.
int MeshShape::IntersectRay(const RVec3* from, const RVec3* dir, f32* t, RVec3* normal) {
    RVec3 local_origin;
    RVec3 local_direction;
    RVec3 local_normal;
    const ValMatrix* f = this->frame;
    SubtractVec3(&local_origin, *from, f->pos);
    f32 x = Dot3(local_origin.x, f->rot.x.x, local_origin.y, f->rot.x.y, local_origin.z, f->rot.x.z);
    f32 y = Dot3(local_origin.x, f->rot.y.x, local_origin.y, f->rot.y.y, local_origin.z, f->rot.y.z);
    f32 z = Dot3(local_origin.x, f->rot.z.x, local_origin.y, f->rot.z.y, local_origin.z, f->rot.z.z);
    local_origin.x = x;
    local_origin.y = y;
    local_origin.z = z;
    MulVecT(&local_direction, dir, &this->frame->rot);
    if (RaycastPMesh(this->mesh, &local_origin, &local_direction, t, &local_normal)) {
        MulVecM(normal, &local_normal, &this->frame->rot);
        return 1;
    }
    return 0;
}

// Returns min and max in mesh space, unlike every other GetBounds.
void MeshShape::GetBounds(RVec3* lo, RVec3* hi) const {
    *lo = this->min;
    *hi = this->max;
}

// Returns the greater of the lengths of the mesh's stored minimum and maximum vectors.
f32 MeshShape::Radius(void) {
    return (f32)sqrt(MaxF(PSVECDotProduct(&this->min, &this->min), PSVECDotProduct(&this->max, &this->max)));
}

// Unused mesh debug hook that supplies the collision mesh and its frame to the wireframe renderer.
void MeshShape::DrawDebug(void) {
    DrawPMeshWireframe(this->mesh, this->frame); }

// Release callback that calls NotifyRemoved on each of the group's count items.
void NotifySolGroupRemoved(void* resource, void* user) {
    SolGroup* group = (SolGroup*)resource;
    for (int i = 0; i < group->count; i++) {
        group->items[i]->NotifyRemoved();
    }
}

// Releases a track.sol reference and requests notification for each object when the reference count reaches zero.
void ReleaseSolGroup(void* resource) { ReleaseResourceWithCallback(resource, NotifySolGroupRemoved, 0); }

// Loads the static-object list resource ('SOBL'): on first load byte-swaps it, turns its offsets into
// pointers and sets up each object.
SolGroup* LoadSolFile(const char* name) {
    u32 info;
    bool swapped = 0;
    SolGroup* group = (SolGroup*)ResourceGet(name, 'SOBL', &info, 0, 0, &swapped);
    if (group && swapped) {
        // Byte order first, then file offsets to pointers.
        SwapWordLocal(&group->count);
        SwapWordLocal(&group->index_count);
        SwapWordLocal(&group->items);
        SwapWordLocal(&group->index);
        SwapWordLocal(&group->nodes);
        Relocate(group->items, (u32)group);
        Relocate(group->nodes, (u32)group);
        Relocate(group->index, (u32)group);
        int i;
        for (i = 0; i < group->count; i++) {
            SwapWord(&group->items[i]);
            Relocate(group->items[i], (u32)group);
        }
        for (i = 0; i < group->index_count; i++) {
            SwapHalf(&group->index[i]);
        }
        SwapQuadtreeNodeBytes(group->nodes, 0);
        for (i = 0; i < group->count; i++) {
            u8* object_mem = (u8*)group->items[i];
            bool sw = swapped;
            u8* vol = object_mem + 0x4C;
            new (object_mem) StaticCollObject(sw, vol);
        }
        group->release = (void (*)(SolGroup*))ReleaseSolGroup;
    }
    return group;
}

// Sets the enabled flag on every static collision object in the supplied group.
void EnableAllStaticColl(SolGroup* group) {
    for (int i = 0; i < group->count; i++) {
        group->items[i]->enabled = 1;
    }
}

// Calls NotifyAdded on each item in a non-null group.
void NotifySolGroupAdded(SolGroup* group) {
    if (group) {
        for (int i = 0; i < group->count; i++) {
            group->items[i]->NotifyAdded();
        }
    }
}

// Updates a static collision object's enabled state and appends a type
// 0xC physics event when its state actually changes.
void SetStaticCollEnabled(StaticCollObject* obj, u32 enabled) {
    if (obj->enabled != enabled) {
        ObjMsg m;
        m.id = obj->id;
        m.visible = enabled;
        AppendPhysEvent(0xC, &m, sizeof(m));
        obj->enabled = enabled;
    }
}

// Unused static object query. Reads dyno from the object's node with unknown as the missing key fallback.
const char* StaticCollObject::DynoName(void) { return node->GetString("dyno", "unknown"); }

// Refreshes the attached volume and drops it (and the anchor) onto the ground.
void StaticCollObject::DropToGround(void) {
    enabled = 1;
    shape->UpdatePosition();
    CollShape* s = shape;
    s32 type = s->type;
    if (type == 'SPHR') {
        AddGroundHeightDeform(((SphereShape*)s)->world_center.x, ((SphereShape*)s)->world_center.z,
                              &((SphereShape*)s)->world_center.y, 0);
        AddGroundHeightDeform(pose.pos.x, pose.pos.z, &pose.pos.y, 0);
    }
    if (type == 'TUBE') {
        f32 dir = pose.rot.z.y > 0.0f ? -1.0f : 1.0f;
        f32 len = ((TubeShape*)shape)->half;
        f32 r = dir * len;
        ValVec3 end;
        AddScaledVec3(&end, pose.pos, pose.rot.z, r);
        AddGroundHeightDeform(end.x, end.z, &pose.pos.y, 0);
    }
}

// Notifies listeners that this static collision object was added only if it has a node.
void StaticCollObject::NotifyAdded(void) {
    if (node) {
        NotifyListenersObjectAdded(this);
    }
}

// Notifies listeners of removal only for a static collision object with a node.
void StaticCollObject::NotifyRemoved(void) {
    if (node) {
        NotifyListenersObjectRemoved(this);
    }
}

// ResolveShapeContact and CollShape::Push report car hits on enabled objects. Only objects with a node (a value node;
// track.sol's file objects have none) also send the car event.
void StaticCollObject::OnCarHit(const RVec3* contact_point, void* car, const RVec3* impulse) {
    if (enabled) {
        HandleCarHitSObj(this, contact_point, (CarBody*)car);
        if (node) {
            ProcessCarEvent(this, contact_point, (CollVolume*)car, impulse);
        }
    }
}

// Copies the IDs, node, shape and pose, then links the shape back
// to its owner. DropToGround enables the object and updates the shape.
StaticCollObject::StaticCollObject(u32 a, u32 b, CollShape* s, const ValMatrix* f, ValueNode* node) {
    id = a;
    this->node = node;
    event_id = b;
    shape = s;
    pose = *f;
    s->SetData((u8*)this);
    DropToGround();
}

// Static object from file data (byte-swapped when `swap`); its collision volume is built in place at
// vol according to the volume's tag.
StaticCollObject::StaticCollObject(bool swap, u8* vol) {
    if (swap) {
        SwapWord(&this->event_id);
        SwapWord(&this->id);
        SwapWords(&this->pose, sizeof(ValMatrix) / sizeof(u32));
    }
    node = 0;
    s32 tag = ((CollShape*)vol)->type;
    if (swap) {
        SwapWord(&tag);
    }
    switch (tag) {
    case 'BOX ':
        this->shape = new (vol) BoxShape(this, swap);
        break;
    case 'SPHR':
        this->shape = new (vol) SphereShape(this, swap);
        break;
    case 'TUBE':
        this->shape = new (vol) TubeShape(this, swap);
        break;
    case 'RING':
        this->shape = new (vol) RingVol(this, swap);
        break;
    case 'PMSH':
        this->shape = new (vol) MeshShape(this, swap);
        break;
    default:
        this->shape = 0;
        break;
    }
    DropToGround();
}

// Tries to load track.msh for collision tests. The file is absent from the shipped tracks, so the pointer stays null.
void LoadTrackMesh(void) { gTrackCollisionMesh = LoadPMesh("track.msh"); }

// If the track collision mesh is present, releases its resource and clears the global pointer.
void UnloadTrackMesh(void) {
    if (gTrackCollisionMesh) {
        ReleasePMesh(gTrackCollisionMesh);
        gTrackCollisionMesh = 0;
    }
}

// Tests the track mesh if present (never: no track.msh, see top). Only a hit writes surface 0x6E and returns 1.
int RaycastTrackMesh(const RVec3* from, const RVec3* dir, f32* t, RVec3* normal, s32* out) {
    if (gTrackCollisionMesh && RaycastPMesh(gTrackCollisionMesh, from, dir, t, normal)) {
        *out = 0x6E;
        return 1;
    }
    return 0;
}

u8 gSpringCarLiftEnabled = 1;  // read by springcar.cpp; last object of .sdata
