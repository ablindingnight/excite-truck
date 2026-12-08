// Collision volumes (0x80198F64-0x801A520C): spheres, flat spheres, sphere groups ("SphereGroupPart")
// and their parts, the mesh-backed track collision ("track.msh"), bounds and debug drawing, and
// the per-type collide dispatch ("Unsupported collision type: Sphere-%x"). Written against raw
// field offsets; the large collide routines are still stubs. Names are guesses apart from the
// strings.
#include "game/common.h"
#include <revolution/MTX/vec.h>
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
#define S32(p, o) (*(s32*)((u8*)(p) + (o)))
#define U32(p, o) (*(u32*)((u8*)(p) + (o)))
#define U8(p, o) (*(u8*)((u8*)(p) + (o)))
#define PTR(p, o) (*(u8**)((u8*)(p) + (o)))

#include "game/pvec3a.h"
#include "game/mathutil.h"

// o = c + d * k
// Helpers unproven (names and existence): one constant load for three products, variable-first operands.
static inline f32 SphAdd(f32 a, f32 b) { return a + b; }
static inline void SphScale(f32* o, const f32* v, f32 k) { o[0] = v[0] * k; o[1] = v[1] * k; o[2] = v[2] * k; }
static inline void SphAddScaled(f32* o, const f32* a, const f32* d, f32 k) { o[0] = a[0] + d[0] * k; o[1] = a[1] + d[1] * k; o[2] = a[2] + d[2] * k; }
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


static inline void MulVec(RVec3* out, const RVec3* in, const RMtx* m) {
    if (out == in) {
        f32 x = Dot3(in->x, m->rot.x.x, in->y, m->rot.y.x, in->z, m->rot.z.x);
        f32 y = Dot3(in->x, m->rot.x.y, in->y, m->rot.y.y, in->z, m->rot.z.y);
        f32 z = Dot3(in->x, m->rot.x.z, in->y, m->rot.y.z, in->z, m->rot.z.z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m->rot.x.x, in->y, m->rot.y.x, in->z, m->rot.z.x);
        out->y = Dot3(in->x, m->rot.x.y, in->y, m->rot.y.y, in->z, m->rot.z.y);
        out->z = Dot3(in->x, m->rot.x.z, in->y, m->rot.y.z, in->z, m->rot.z.z);
    }
}

static inline void MulVecT(RVec3* out, const RVec3* in, const RMtx* m) {
    if (out == in) {
        f32 x = Dot3(in->x, m->rot.x.x, in->y, m->rot.x.y, in->z, m->rot.x.z);
        f32 y = Dot3(in->x, m->rot.y.x, in->y, m->rot.y.y, in->z, m->rot.y.z);
        f32 z = Dot3(in->x, m->rot.z.x, in->y, m->rot.z.y, in->z, m->rot.z.z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m->rot.x.x, in->y, m->rot.x.y, in->z, m->rot.x.z);
        out->y = Dot3(in->x, m->rot.y.x, in->y, m->rot.y.y, in->z, m->rot.y.z);
        out->z = Dot3(in->x, m->rot.z.x, in->y, m->rot.z.y, in->z, m->rot.z.z);
    }
}

#include "game/w3.h"


class VGroup {
public:
    virtual ~VGroup(void);  // 0x08 (a CollShape: slot 0 is its destructor)
    virtual void v0C(void);
    virtual void v10(u8* a);
};

extern "C" void fn_801A4A10(u8* p, const RVec3* c, void* f, const RVec3* b);

// A rotation plus a translation.
// Xform: common.h's PlainValMatrix (it was Mat3x3 f32 m[9] + XVec3 f32 v[3]).

class VEx;

#include "game/vdel.h"

struct SphGroupDel {
    u8 pad0[0x24];    // offset 0x0
    VDel* vols[20];   // offset 0x24
};

// A bounding plane: unit normal plus distance.


struct Pose12s {
    u32 w[12];
};

class VMesh {
public:
    virtual ~VMesh(void);  // 0x08 (a CollShape: slot 0 is its destructor)
    virtual void v0C(void);
    virtual void v10(void);
    virtual void v14(void);
    virtual void v18(void);
    virtual void v1C(void);
    virtual void v20(void);
    virtual void v24(void);
    virtual void v28(void);
    virtual void v2C(u8* vol);
};

extern "C" {
void FindSphereMeshContacts(u8* mesh, const RVec3* c, RVec3* hits, int* n, u32 mask, f32 r);
void DropAttachedVolumeToGround(u8* p);
}

class VSet;

// A sphere group's full layout as far as it is used here.
struct SphGroupAll {
    u8 pad0[0x20];      // offset 0x0
    u32 setA;           // offset 0x20
    VSet* vols[16];     // offset 0x24
    f32 sph[16][4];     // offset 0x64
    u8 pad164[0xC];     // offset 0x164
    f32 radius;         // offset 0x170
    s32 count;          // offset 0x174
    f32 radius2;        // offset 0x178
};

extern "C" {
void HandleCarHitSObj(u8*, const RVec3*, void*);  // (SObj*, const Vec*, Car*) in soevent.cpp
void ProcessCarEvent(u8* p, const RVec3* c, void* f, const RVec3* b);
}

// The per-volume cached values cleared on reset.
struct SphCache {
    u8 pad0[0x64];  // offset 0x0
    f32 v[24];      // offset 0x64
};

// The volume interface viewed through its two setters.
class VSet {
public:
    virtual ~VSet(void);  // CollShape family: destructor at 0x08, SetSurface (SetA) at 0x40
    virtual void s0C(void);
    virtual void s10(void);
    virtual void s14(void);
    virtual void s18(void);
    virtual void s1C(void);
    virtual void s20(void);
    virtual void s24(void);
    virtual void s28(void);
    virtual void s2C(void);
    virtual void s30(void);
    virtual void s34(void);
    virtual void s38(void);
    virtual void s3C(void);
    virtual void SetA(u32 v);
    virtual void SetB(u32 v);
};

struct SphGroupSet {
    u8 pad0[0x24];    // offset 0x0
    VSet* vols[20];   // offset 0x24
};

// A sphere group: its member volumes start at +0x24.
struct SphGroup {
    u8 pad0[0x24];   // offset 0x0
    VEx* vols[20];   // offset 0x24
};
extern s32 gPhysicsFrame;
extern "C" void SetRagdollShapeParams(u8* p, f32 r, u32 a, u32 b);

// A collision shape (CollShape family: destructor at 0x08, vf20 friction, Radius 0x3C).
class VEx {
public:
    virtual ~VEx(void);
    virtual void v0C(void);
    virtual void v10(void);
    virtual void v14(void);
    virtual void v18(const char* a, const char* b);
    virtual void v1C(const RVec3* imp, const RVec3* at, u32 a, u32 b);  // push
    virtual void v20(u32 who, const RVec3* f, const RVec3* at, u32 a, u32 b, u32 c, f32 w);  // friction
    virtual void v24(void);
    virtual void v28(void);
    virtual void v2C(void);
    virtual u8* v30(void);
    virtual void v34(u8* q);
    virtual void v38(void);
    virtual f32 v3C(void);  // bounding radius
    virtual void v40(int surface);  // SetSurface
    virtual void v44(void);
    virtual void v48(void);
    virtual void v4C(void);
    virtual u8* v50(void);
    virtual u8* v54(void);
};

#define VE(p) ((VEx*)(p))


extern "C" {
double sqrt(double x);
void DrawDebugSphere(u8* c, f32 r, u32 color);
void ScaleAndDrawDebugFrame(u8* m, f32 a, f32 b, f32 c, u32 color);
void SwapPMesh(u8* p);
void fn_801CFF14(u8* p);
void DrawPMeshWireframe(u8* p, u32 a);
u8* LoadPMesh(const char* name);
int RaycastPMesh(u8* m, const RVec3* org, const RVec3* dir, f32* t, RVec3* nrm);  // pmesh.cpp (PMesh*, PVec3: same layouts)
void fn_8012C4E4(void* a, void* fn, int b);
void fn_801796EC(int kind, void* msg, int size);
void fn_801D0650(u8* p);
void fn_801D06C4(u8* p);
int CollideSphereWithPoint(u8* p, const f32* c, const RVec3* at, u32 a, u32 b, f32 r);
int CollideSpheresAt(u8* p, const f32* cv, u8* q, const f32* dv, u32 a, u32 b, f32 r, f32 s);
int CollideSphereCapsule(u8* p, u8* c, u8* q, f32 r);
void ResolveSphereGroundCollision(u8* p, const f32* c, f32* d, f32 r);
int IntersectRaySphere(const f32* from, const f32* dir, f32* t, f32* n, const f32* c, f32 r);
// CollShape and its interface are declared in game/collshape.h.

void fn_801A49FC(u8* p);
void fn_801A49E8(u8* p);
void fn_801A44D4(SolGroup* g);
void SetStaticCollEnabled(u8* p, u32 v);
}

void* operator new(size_t size, const char* tag);
void operator delete(void* p);

ModuleTag lbl_8055E590;
UnkStaticFFFF lbl_8055E598;
UnkStaticFFFF lbl_8055E59C;
u8* gTrackCollisionMesh;  // track collision mesh
u8 lbl_8055E5A4;        // warned: ring vs box
u8 lbl_8055E5A5;        // warned: ring vs ragdoll

extern "C" {

}  // extern "C"

// One penetrated face or edge: push direction and depth.
struct PolyPush {
    RVec3 n;  // offset 0x0
    f32 d;    // offset 0xC
};


extern "C" {

// Sphere (centre c, radius r, moving along vel) against a polyhedron volume. In the volume's frame it
// collects every face the sphere reaches (allowing for its motion) and every rounded edge it cuts into,
// pushes the centre out by their depth-weighted average and returns the contact point, depth and normal.
int CollideSpherePolyhedron(const f32* c, u32 world, f32* hit, f32* depth, f32* n, const f32* vel, f32 r) {
    f32 d;
    f32 x;
    f32 m;
    f32 dep;
    PolyPlane* pl;
    PolyCurve* cv;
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
    RVec3 lc;
    lc.x = c[0] - f->pos.x;
    lc.y = c[1] - f->pos.y;
    lc.z = c[2] - f->pos.z;
    {
        x = Dot3(lc.x, f->rot.x.x, lc.y, f->rot.x.y, lc.z, f->rot.x.z);
        y = Dot3(lc.x, f->rot.y.x, lc.y, f->rot.y.y, lc.z, f->rot.y.z);
        z = Dot3(lc.x, f->rot.z.x, lc.y, f->rot.z.y, lc.z, f->rot.z.z);
        lc.x = x;
        lc.y = y;
        lc.z = z;
    }
    RVec3 lo = *(RVec3*)&((PolyShape*)o)->lo;
    RVec3 hi = *(RVec3*)&((PolyShape*)o)->hi;
    if (lc.x > hi.x + r || lc.y > hi.y + r || lc.z > hi.z + r || lc.x < lo.x - r || lc.y < lo.y - r ||
        lc.z < lo.z - r) {
        return 0;
    }
    RVec3 lv;
    MulVecT(&lv, (const RVec3*)vel, ((PolyShape*)o)->frame);
    sum = 0.0f;
    count = 0;
    PolyPush push[9];

    pl = ((PolyShape*)o)->planes;
    for (int i = 0; i < ((PolyShape*)o)->n; pl++, i++) {
        f64 mag = __fabs(PSVECDotProduct((const Vec*)&lv, (const Vec*)&pl->n));
        a = (f32)mag;
        f32 distance = PSVECDotProduct((const Vec*)&lc, (const Vec*)&pl->n) - pl->d;
        d = distance + a;
        if (d >= 0.001f) {
            sum += d * d;
            q = &push[count++];
            q->n = *(RVec3*)&pl->n;
            q->d = d;
        }
    }
    cv = ((PolyShape*)o)->curves;
    for (int i = 0; i < ((PolyShape*)o)->fDC; cv++, i++) {
        RVec3 dd;
        dd.x = lc.x - cv->center.x;
        dd.y = lc.y - cv->center.y;
        dd.z = lc.z - cv->center.z;
        t = -PSVECDotProduct((const Vec*)&dd, (const Vec*)&cv->axis);
        dd.x += cv->axis.x * t;
        dd.y += cv->axis.y * t;
        dd.z += cv->axis.z * t;
        m = PSVECMag((const Vec*)&dd.x);
        pen = cv->radius - m;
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
    RVec3 pc = lc;
    q = push;
    for (; count > 0; count--, q++) {
        sq = q->d * q->d;
        k = -q->d * (inv * sq);
        pc.x += q->n.x * k;
        pc.y += q->n.y * k;
        pc.z += q->n.z * k;
    }
    RVec3 w;
    g = ((PolyShape*)o)->frame;
    MulVec(&w, &pc, g);
    w.x += g->pos.x;
    w.y += g->pos.y;
    w.z += g->pos.z;
    RVec3 dv;
    dv.x = w.x - c[0];
    dv.y = w.y - c[1];
    dv.z = w.z - c[2];
    m = PSVECMag((const Vec*)&dv.x);
    dep = r - m;
    *depth = dep;
    if (dep > 0.0f) {

        hit[0] = w.x;
        hit[1] = w.y;
        k = -1.0f / m;
        hit[2] = w.z;
        n[0] = dv.x * k;
        n[1] = dv.y * k;
        n[2] = dv.z * k;
        return 1;
    }
    return 0;
}

// Friction impulse at contact point pt (normal n) between volumes a and b: the opposing tangential
// relative velocity, scaled by -1000 and clamped to half of mu * (a's + b's friction).
void ComputeFrictionImpulse(RVec3* out, const RVec3* pt, const RVec3* n, u8* a, u8* b, f32 mu) {
    RVec3 dn;
    RVec3 rel;
    RVec3 va;
    RVec3 vb;
    RVec3 f;
    RigidBody* ra = (RigidBody*)((CollShape*)a)->owner;
    RigidBody* rb = (RigidBody*)((CollShape*)b)->owner;
    if (ra) {
        ra->VelAt(&va, pt);
    } else {
        va.x = 0.0f;
        va.y = 0.0f;
        va.z = 0.0f;
    }
    if (rb) {
        rb->VelAt(&vb, pt);
    } else {
        vb.x = 0.0f;
        vb.y = 0.0f;
        vb.z = 0.0f;
    }
    rel.x = va.x - vb.x;
    rel.y = va.y - vb.y;
    rel.z = va.z - vb.z;
    f32 d = PSVECDotProduct((const Vec*)n, (const Vec*)&rel);
    dn.x = n->x * d;
    dn.y = n->y * d;
    dn.z = n->z * d;
    rel.x = rel.x - dn.x;
    rel.y = rel.y - dn.y;
    rel.z = rel.z - dn.z;
    f.x = rel.x;
    f.y = rel.y;
    f.z = rel.z;
    f.x *= -1000.0f;
    f.y *= -1000.0f;
    f.z *= -1000.0f;
    f32 mag = PSVECMag((const Vec*)&f.x);
    f32 fb = ((CollShape*)b)->skin;
    f32 fa = ((CollShape*)a)->skin;
    f32 lim = 0.5f * mu * (fa + fb);
    if (mag > lim) {
        f32 k = lim / mag;
        f.x *= k;
        f.y *= k;
        f.z *= k;
    }
    *out = f;
}

void NotifyCarHitWall(u8* p, void* w) {
    u32 t = ((CollVolume*)p)->type;
    if (t == 'PCAR' || t == 'ACAR') {
        ((SpringCar*)p)->HitWall((WallObj*)w);
    }
}

void fn_801BEAEC(int car, int wheel, PVec3A* out);                       // wheel position (masslist.cpp)
void BlendCarContact(int car, int wheel, const RVec3* at, const PVec3A* n);  // wheel contact (masslist.cpp)

static inline int IsCarObj(const u8* o) {
    if (o) {
        switch (((const CollVolume*)o)->type) {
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
void ProcessCollisionResponse(u8* p, u8* q, const RVec3* at, const RVec3* f, const f32* n, u32 a);  // collision sound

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
f32 fn_8018AE7C(u8* car);
void fn_802C1A0C(PlayerCtx* c, int car);
}

// Resolves one contact between volumes p and q at point x along normal n (pointing into p) with compression s:
// volumes tagged 1000+ only report the touch; otherwise a spring push at heights clamped to +-5 ft, and while
// closing, the restitution and clamped friction impulses through both bodies' inverse inertia, plus a car-hit
// event for hard enough player crashes.
static inline f32 InvMass(f32 m) { return 1.0f / m; }

static inline f32 VDot(const RVec3* a, const RVec3* b) { return PSVECDotProduct((const Vec*)a, (const Vec*)b); }

void fn_80199894(u8* p, u8* q, const RVec3* pt, const RVec3* n, u32 a, u32 b, f32 s, f32 u, f32 v) {
    RVec3 pa;
    RVec3 pq;
    RVec3 imp;
    RVec3 va;
    RVec3 vb;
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
    RVec3 z1;
    RVec3 z2;
    RVec3 z3;
    RVec3 z4;
    RMtx* fp;
    RMtx* fq;
    RigidBody* pb;
    RigidBody* qb;
    s32 pk = ((CollShape*)p)->surface;
    s32 qk = ((CollShape*)q)->surface;
    fp = ((CollShape*)p)->frame;
    fq = ((CollShape*)q)->frame;
    pb = (RigidBody*)((CollShape*)p)->owner;
    qb = (RigidBody*)((CollShape*)q)->owner;
    if (qk == 0x3EA) {
        NotifyCarHitWall((u8*)pb, q);
        return;
    }
    if (qk >= 1000 && pb && IsCarObj((u8*)pb)) {
        GetGameMode()->CarHit((u8*)pb, qk, q);
    }
    if (qk >= 1000 || pk >= 1000) {
        z1.x = 0.0f;
        z1.y = 0.0f;
        z1.z = 0.0f;
        VE(p)->v1C(&z1, pt, qk, (u32)qb);
        z2.x = 0.0f;
        z2.y = 0.0f;
        z2.z = 0.0f;
        VE(q)->v1C(&z2, pt, pk, (u32)pb);
        z3.x = 0.0f;
        z3.y = 0.0f;
        z3.z = 0.0f;
        VE(q)->v20((u32)p, &z3, pt, qk, (u32)pt, (u32)pb, 0.001f);
        z4.x = 0.0f;
        z4.y = 0.0f;
        z4.z = 0.0f;
        VE(p)->v20((u32)q, &z4, pt, pk, (u32)pt, (u32)qb, 0.001f);
        return;
    }
    pa.x = pt->x;
    pa.y = pt->y;
    pa.z = pt->z;
    pq.x = pt->x;
    pq.y = pt->y;
    pq.z = pt->z;
    if (pb && qb) {
        f32 ha = MaxF(MinF(1.5239999f, ((CollShape*)p)->frame->pos.y - pt->y), -1.5239999f);
        f32 hb = MaxF(MinF(1.5239999f, ((CollShape*)q)->frame->pos.y - pt->y), -1.5239999f);
        pa.y = pt->y + 0.95f * ha;
        pq.y = pt->y + 0.95f * hb;
    }
    if (pb) {
        pb->VelAt(&va, pt);
    } else {
        va.x = 0.0f;
        va.y = 0.0f;
        va.z = 0.0f;
    }
    if (qb) {
        qb->VelAt(&vb, pt);
    } else {
        vb.x = 0.0f;
        vb.y = 0.0f;
        vb.z = 0.0f;
    }
    rel.x = va.x - vb.x;
    rel.y = va.y - vb.y;
    rel.z = va.z - vb.z;
    f32 vn = PSVECDotProduct((const Vec*)&rel, (const Vec*)n);
    f32 st = MaxF(((CollShape*)p)->stiff, ((CollShape*)q)->stiff);
    if (vn > 0.0f) {
        st *= 0.8f;
    }
    f32 k = s * st;
    if (k > 222500.0f) {
        k = 222500.0f;
    }
    f32 kk = 0.5f * k;
    imp.x = n->x * kk;
    imp.y = n->y * kk;
    imp.z = n->z * kk;
    fr.x = 0.0f;
    fr.y = 0.0f;
    fr.z = 0.0f;
    ComputeFrictionImpulse(&fr, pt, n, p, q, k);
    RVec3* rp = &rel;
    imp.x += fr.x;
    imp.y += fr.y;
    imp.z += fr.z;
    ra.x = pt->x - fp->pos.x;
    ra.y = pt->y - fp->pos.y;
    ra.z = pt->z - fp->pos.z;
    rb.x = pt->x - fq->pos.x;
    rb.y = pt->y - fq->pos.y;
    rb.z = pt->z - fq->pos.z;
    if (vn < 0.0f) {
        PSVECCrossProduct((const Vec*)&ra, (const Vec*)n, (Vec*)&ca);
        PSVECCrossProduct((const Vec*)&rb, (const Vec*)n, (Vec*)&cb);
        if (pb) {
            MulVec(&ia, &ca, (RMtx*)&pb->worldInvI);
        } else {
            ia.x = 0.0f;
            ia.y = 0.0f;
            ia.z = 0.0f;
        }
        PSVECCrossProduct((const Vec*)&ia, (const Vec*)&ra, (Vec*)&ta);
        if (qb) {
            MulVec(&ib, &cb, (RMtx*)&qb->worldInvI);
        } else {
            ib.x = 0.0f;
            ib.y = 0.0f;
            ib.z = 0.0f;
        }
        PSVECCrossProduct((const Vec*)&ib, (const Vec*)&rb, (Vec*)&tb);
        tt.x = ta.x + tb.x;
        tt.y = ta.y + tb.y;
        tt.z = ta.z + tb.z;
        f32 ima = pb ? InvMass(((RigidBody*)pb)->mass) : 0.0f;
        f32 imb = qb ? InvMass(((RigidBody*)qb)->mass) : 0.0f;
        f32 e = 0.0f;
        if (-vn < 8.888889f) {
            e = 0.2f;
        }
        f32 j = -(1.0f + e) * PSVECDotProduct((const Vec*)rp, (const Vec*)n) / (ima + imb + VDot(n, &tt));
        J.x = n->x * j;
        J.y = n->y * j;
        J.z = n->z * j;
        f32 fq2 = ((CollShape*)q)->skin;
        f32 fp2 = ((CollShape*)p)->skin;
        f32 mu = 0.5f * (fp2 + fq2);
        tv.x = rel.x + n->x * -vn;
        tv.y = rel.y + n->y * -vn;
        tv.z = rel.z + n->z * -vn;
        f32 tl = PSVECMag((const Vec*)&tv.x);
        if (tl > 0.05f) {
            f32 inv = 1.0f / MaxF(tl, 0.05f);
            tv.x *= inv;
            tv.y *= inv;
            tv.z *= inv;
            PSVECCrossProduct((const Vec*)&ra, (const Vec*)&tv, (Vec*)&ca2);
            PSVECCrossProduct((const Vec*)&rb, (const Vec*)&tv, (Vec*)&cb2);
            if (pb) {
                MulVec(&ia2, &ca2, (RMtx*)&pb->worldInvI);
            } else {
                ia2.x = 0.0f;
                ia2.y = 0.0f;
                ia2.z = 0.0f;
            }
            PSVECCrossProduct((const Vec*)&ia2, (const Vec*)&ra, (Vec*)&ta2);
            if (qb) {
                MulVec(&ib2, &cb2, (RMtx*)&qb->worldInvI);
            } else {
                ib2.x = 0.0f;
                ib2.y = 0.0f;
                ib2.z = 0.0f;
            }
            PSVECCrossProduct((const Vec*)&ib2, (const Vec*)&rb, (Vec*)&tb2);
            tt2.x = ta2.x + tb2.x;
            tt2.y = ta2.y + tb2.y;
            tt2.z = ta2.z + tb2.z;
            f32 jt = -1.0f * PSVECDotProduct((const Vec*)rp, (const Vec*)&tv) / (ima + imb + VDot(&tv, &tt2));
            jt = ClampExt(jt, (f32)__fabs(j * mu));
            J.x = J.x + tv.x * jt;
            J.y = J.y + tv.y * jt;
            J.z = J.z + tv.z * jt;
        }
        f32 w = 1.0f;
        if (pb && IsCarObj((u8*)pb) && (u32)(qk - 0x73) <= 1) {
            int fast = 1;
            if (!((CarBody*)pb)->f25C8) {
                bool big = ((CarBody*)pb)->f25BC > __float_epsilon[0];
                if (!big) {
                    fast = 0;
                }
            }
            if ((fast || qk == 0x74) && PSVECDotProduct((const Vec*)&J, (const Vec*)&J) >= 10000.0f &&
                ((CarBody*)pb)->speed > 6.6666665f && VE(q)->v30()) {
                f32 sc = fn_8018AE7C((u8*)pb);
                J.x *= sc;
                J.y *= sc;
                J.z *= sc;
                PlayerCtx* ctx = (PlayerCtx*)VE(q)->v30();
                int was = ctx->Get();
                fn_802C1A0C(ctx, ((CarBody*)pb)->index);
                int now = ctx->Get();
                if (was && !now) {
                    ctx->Set(was);
                    fn_801A4A10(((CollShape*)q)->data, pt, pb, &J);
                    ctx->Set(now);
                }
            }
        }
        VE(p)->v20((u32)q, &J, &pa, ((CollShape*)q)->surface, (u32)pt, (u32)qb, w);
        J.x *= -1.0f;
        J.y *= -1.0f;
        J.z *= -1.0f;
        VE(q)->v20((u32)p, &J, &pq, ((CollShape*)p)->surface, (u32)pt, (u32)pb, w);
        if (a) {
            ProcessCollisionResponse((u8*)a, (u8*)b, pt, &J, &n->x, ((CollShape*)q)->surface);
        } else {
            ProcessCollisionResponse(p, q, pt, &J, &n->x, ((CollShape*)q)->surface);
        }
    }
    VE(p)->v1C(&imp, &pa, ((CollShape*)q)->surface, (u32)qb);
    imp.x *= -1.0f;
    imp.y *= -1.0f;
    imp.z *= -1.0f;
    VE(q)->v1C(&imp, &pq, ((CollShape*)p)->surface, (u32)pb);
}

u32 CollShape::vf30(void) {
    return (u32)this->data; }


// Contact between p and q along n; volumes without an owner hand the test to q with the normal flipped.
void DispatchSphereContact(u8* p, u8* q, const RVec3* x, const RVec3* n, u32 a, u32 b, f32 s, f32 u, f32 v) {
    if (((CollShape*)p)->owner || a) {
        fn_80199894(p, q, x, n, a, b, s, u, v);
    } else {
        RVec3 m;
        SphScale(&m.x, &n->x, -1.0f);
        fn_80199894(q, p, x, &m, b, a, s, v, u);
    }
}

f32 CalculateContactImpulse(const u8* com, const RVec3* v, const u8* iinv, const RVec3* at, const f32* n, f32 mass, f32 e);
void ProcessCollisionResponse(u8* p, u8* q, const RVec3* at, const RVec3* f, const f32* n, u32 a);  // collision sound

// Sphere (c, r) of p against the point at: a spring push along the normal, then friction from the body.
int CollideSphereWithPoint(u8* p, const f32* c, const RVec3* at, u32 a, u32 b, f32 r) {
    PVec3A d;
    PVec3A n;
    RVec3 vel;
    RVec3 imp;
    RVec3 fr;
    d.v[0] = c[0] - at->x;
    d.v[1] = c[1] - at->y;
    d.v[2] = c[2] - at->z;
    f32 len = PSVECMag((const Vec*)d.v);
    RigidBody* rb = (RigidBody*)((CollShape*)p)->owner;
    if (len > 0.001f && len < r) {
        f32 pen = r - len;
        f32 inv = 1.0f / len;
        n.v[0] = d.v[0] * inv;
        n.v[1] = d.v[1] * inv;
        n.v[2] = d.v[2] * inv;
        rb->VelAt(&vel, at);
        f32 k = pen * ((CollShape*)p)->stiff;
        PSVECDotProduct((const Vec*)&vel, (const Vec*)n.v);
        imp.x = n.v[0] * k;
        imp.y = n.v[1] * k;
        imp.z = n.v[2] * k;
        VE(p)->v1C(&imp, at, a, 0);
        f32 f = CalculateContactImpulse((u8*)&rb->mtx.pos, &vel, (u8*)&rb->worldInvI, at, n.v, ((RigidBody*)rb)->mass, 0.3f);
        if (f > 0.0f) {
            fr.x = n.v[0] * f;
            fr.y = n.v[1] * f;
            fr.z = n.v[2] * f;
            f32 lo = 0.001f;
            f32 w = lo > pen ? lo : pen;
            VE(p)->v20(b, &fr, at, a, 0, 0, w);
            ProcessCollisionResponse(p, 0, at, &fr, n.v, a);
        }
        return 1;
    }
    return 0;
}

void fn_8019AA18(u8* p, u32 a, u32 b, u32 c) { CollideSphereWithPoint(p, &((SphereShape*)p)->f34, (RVec3*)a, b, c, ((SphereShape*)p)->radius); }

extern f32 __float_epsilon[];  // FLT_EPSILON


// Sphere (c, r) of p against sphere (d, s) of q: reports the contact (normal flattened in y) to the
// volume that has an owner.
static inline f32 SphereMagnitude(f32 value) { f64 wide = __fabs(value); return (f32)wide; }

int CollideSpheresAt(u8* p, const f32* cv, u8* q, const f32* dv, u32 a, u32 b, f32 r, f32 s) {
    PVec3A dd;
    PVec3A n;
    PVec3A at;
    dd.v[0] = cv[0] - dv[0];
    dd.v[1] = cv[1] - dv[1];
    dd.v[2] = cv[2] - dv[2];
    f32 rs = r + s;
    int hit = 0;
    if (SphereMagnitude(dd.v[0]) < rs && FAbs(dd.v[2]) < rs && FAbs(dd.v[1]) < rs) {
        f32 dist = PSVECMag((const Vec*)dd.v);
        if (!(FAbs(dist) <= __float_epsilon[0])) {
            f32 pen = s + (-dist + r);
            if (pen > 0.0f) {
                f32 inv = 1.0f / dist;
                n.v[0] = dd.v[0] * inv;
                n.v[1] = dd.v[1] * inv;
                n.v[2] = dd.v[2] * inv;
                n.v[1] *= 0.2f;
                PSVECNormalize((const Vec*)n.v, (Vec*)n.v);
                f32 k = -0.5f * ((r + dist) - s);
                at.v[0] = cv[0] + n.v[0] * k;
                at.v[1] = cv[1] + n.v[1] * k;
                at.v[2] = cv[2] + n.v[2] * k;
                if (((CollShape*)p)->owner) {
                    DispatchSphereContact(p, q, (const RVec3*)at.v, (RVec3*)n.v, a, b, pen, 0.0f, 0.0f);
                } else {
                    n.v[0] *= -1.0f;
                    n.v[1] *= -1.0f;
                    n.v[2] *= -1.0f;
                    DispatchSphereContact(q, p, (const RVec3*)at.v, (RVec3*)n.v, a, b, pen, 0.0f, 0.0f);
                }
                hit = 1;
            }
        }
    }
    return hit;
}

extern "C" int fn_801E9F08(u8* hint, const f32* at, RVec3* pos, RVec3* n, int* surf, f32 maxDist);

// Sphere (centre c, radius r) on the ground: every track-mesh hit pushes via CollideSphereWithPoint; then the
// ground contact gives a spring impulse, a clamped friction force (with d, the slip accumulator, nudged
// by the tangential velocity), a spin damping torque and the bounce/sound events. Off the ground d is cleared.
void ResolveSphereGroundCollision(u8* p, const f32* c, f32* d, f32 r) {
    RVec3 hits[64];
    RVec3 pt;
    RVec3 nrm;
    RVec3 dv;
    RVec3 v;
    RVec3 imp;
    RVec3 vt;
    RVec3 f;
    RVec3 t;
    RVec3 fr;
    int n;
    int surf;
    RigidBody* o = (RigidBody*)((CollShape*)p)->owner;
    if (gTrackCollisionMesh) {
        n = 64;
        FindSphereMeshContacts(gTrackCollisionMesh, (const RVec3*)c, hits, &n, 0, r);
        RVec3* h = hits;
        for (int i = 0; i < n; h++, i++) {
            CollideSphereWithPoint(p, c, h, 0x6E, 0, r);
        }
    }
    if (fn_801E9F08((u8*)o->hint, c, &pt, &nrm, &surf, r)) {
        f32 dx = c[0] - pt.x;
        f32 dy = c[1] - pt.y;
        f32 dz = c[2] - pt.z;
        dv.x = dx;
        dv.y = dy;
        dv.z = dz;
        f32 depth = r - PSVECDotProduct((const Vec*)&nrm, (const Vec*)&dv);
        o->VelAt(&v, &pt);
        f32 k = depth * ((CollShape*)p)->stiff;
        f32 vn = -PSVECDotProduct((const Vec*)&v, (const Vec*)&nrm);
        f32 ny = nrm.y;
        f32 nx = nrm.x;
        imp.x = nx * k;
        imp.y = ny * k;
        imp.z = nrm.z * k;
        vt.x = v.x + nx * vn;
        vt.y = v.y + ny * vn;
        vt.z = v.z + nrm.z * vn;
        SphAddScaled(d, d, &vt.x, 0.016683351f);
        f32 dm = PSVECMag((const Vec*)d);
        if (dm > 0.02f) {
            f32 s = 0.02f / dm;
            d[0] *= s;
            d[1] *= s;
            d[2] *= s;
        }
        SphScale(&f.x, &vt.x, -75000.0f);
        const f32 value = -2400.0f;
        f32 mass = ((RigidBody*)o)->mass;
        f32 m = mass * value;
        f.x = f.x + d[0] * m;
        f.y = f.y + d[1] * m;
        f.z = f.z + d[2] * m;
        f32 fm = PSVECMag((const Vec*)&f.x);
        f32 lim = k * ((CollShape*)p)->skin;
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
        f32 w = -PSVECDotProduct((const Vec*)&o->avel, (const Vec*)&nrm);
        w = 0.1f * (w * k);
        t.x = nrm.x * w;
        t.y = nrm.y * w;
        t.z = nrm.z * w;
        o->AddTorque(&t);
        VE(p)->v1C(&imp, &pt, surf, 0);
        f32 e = 0.33f * CalculateContactImpulse((u8*)&o->mtx.pos, &v, (u8*)&o->worldInvI, &pt, &nrm.x, ((RigidBody*)o)->mass, 0.0f);
        if (e > 0.0f) {
            fr.x = nrm.x * e;
            fr.y = nrm.y * e;
            fr.z = nrm.z * e;
            f32 lo = 0.001f;
            f32 ww = lo > depth ? lo : depth;
            VE(p)->v20(0, &fr, &pt, surf, 0, 0, ww);
            ProcessCollisionResponse(p, 0, &pt, &fr, &nrm.x, surf);
        }
    } else {
        d[0] = 0.0f;
        d[1] = 0.0f;
        d[2] = 0.0f;
    }
}

int CollideSphereSphere(u8* p, u8* q, u32 a, u32 b) {
    f32 s = ((SphereShape*)q)->radius;
    return CollideSpheresAt(p, &((SphereShape*)p)->f34, q, &((SphereShape*)q)->f34, a, b, ((SphereShape*)p)->radius, s);
}

// Sphere (centre c, radius r) against the side of tube q: in tube space, within the half length and off
// the axis, a contact at the tube surface with the radial normal.
int CollideSphereTubeSide(u8* p, const f32* c, u8* q, f32 r) {
    RMtx* f = ((CollShape*)q)->frame;
    RVec3 l;
    l.x = c[0] - f->pos.x;
    l.y = c[1] - f->pos.y;
    l.z = c[2] - f->pos.z;
    f32 x = Dot3(l.x, f->rot.x.x, l.y, f->rot.x.y, l.z, f->rot.x.z);
    f32 y = Dot3(l.x, f->rot.y.x, l.y, f->rot.y.y, l.z, f->rot.y.z);
    f32 z = Dot3(l.x, f->rot.z.x, l.y, f->rot.z.y, l.z, f->rot.z.z);
    l.x = x;
    l.y = y;
    l.z = z;
    f32 len = ((TubeShape*)q)->half;
    if (l.z < len && l.z > -len) {
        f32 dist = (f32)sqrt(Sq(l.x) + Sq(l.y));
        if (!((f32)__fabs(dist) <= __float_epsilon[0])) {
            f32 R = ((TubeShape*)q)->rad;
            r += -dist + R;
            if (r > 0.0f) {
                RVec3 cc;
                cc.x = c[0];
                cc.y = c[1];
                cc.z = c[2];
                RVec3 ct;
                ct.x = f->pos.x;
                ct.y = f->pos.y;
                ct.z = f->pos.z;
                RVec3 s;
                RVec3 w;
                RVec3 nw;
                RVec3 n;
                RVec3 nn;
                s.x = l.x;
                s.y = l.y;
                s.z = 0.0f;
                f32 k = (((TubeShape*)q)->rad - r) / dist;
                s.x *= k;
                s.z = l.z;
                s.y *= k;
                RMtx* m = ((CollShape*)q)->frame;
                MulVec(&w, &s, m);
                w.x += m->pos.x;
                w.y += m->pos.y;
                w.z += m->pos.z;
                n.x = l.x;
                n.y = l.y;
                n.z = 0.0f;
                PSVECNormalize((const Vec*)&n.x, (Vec*)&n.x);
                MulVec(&nw, &n, ((CollShape*)q)->frame);
                nn = nw;
                DispatchSphereContact(p, q, &w, &nn, 0, 0, r, 0.0f, 0.0f);
                return 1;
            }
        }
    }
    return 0;
}

extern "C" void DebugPrint(const char* fmt, ...);
extern "C" void fn_802E317C(const char* fmt, ...);

// l = (p - frame origin) in the frame's axes.
static inline void ToBoxSpace(RVec3* l, const RVec3* p, const RMtx* f) {
    f32 dx = p->x - f->pos.x;
    f32 dy = p->y - f->pos.y;
    f32 dz = p->z - f->pos.z;
    l->x = Dot3(dx, f->rot.x.x, dy, f->rot.x.y, dz, f->rot.x.z);
    l->y = Dot3(dx, f->rot.y.x, dy, f->rot.y.y, dz, f->rot.y.z);
    l->z = Dot3(dx, f->rot.z.x, dy, f->rot.z.y, dz, f->rot.z.z);
}

// Clamps box-space point l into the box of half extents ext.
static inline void ClampToBox(RVec3* l, const RVec3* ext) {
    l->x = MaxF(MinF(ext->x, l->x), -ext->x);
    l->y = MaxF(MinF(ext->y, l->y), -ext->y);
    l->z = MaxF(MinF(ext->z, l->z), -ext->z);
}

// collide_explicit_sphere_box: sphere p (centre c, radius r) against box q (half extents at 0x24). The closest
// box point gives the compression; a sphere centre already inside the box ("delta_length" ~ 0) is treated as
// tunneling and pushed back along the box body's velocity when it moves fast enough.
int CollideExplicitSphereBox(u8* p, u8* q, const RVec3* c, u32 debug, f32 r) {
    RMtx f = *(RMtx*)VE(q)->v50();
    const RVec3* ext = (const RVec3*)&((BoxShape*)q)->half;
    RVec3 l;
    RVec3 cp;
    RVec3 d;
    {
        l.x = c->x - f.pos.x;
        l.y = c->y - f.pos.y;
        l.z = c->z - f.pos.z;
        f32 x = Dot3(l.x, f.rot.x.x, l.y, f.rot.x.y, l.z, f.rot.x.z);
        f32 y = Dot3(l.x, f.rot.y.x, l.y, f.rot.y.y, l.z, f.rot.y.z);
        f32 z = Dot3(l.x, f.rot.z.x, l.y, f.rot.z.y, l.z, f.rot.z.z);
        l.x = x;
        l.y = y;
        l.z = z;
    }
    if (debug) {
        DebugPrint("cesb: cp1: %f, %f, %f R:(%f, %f, %f)", l.x, l.y, l.z, LoadF(&ext->x), LoadF(&ext->y), LoadF(&ext->z));
    }
    ClampToBox(&l, ext);
    MulVec(&cp, &l, &f);
    cp.x = cp.x + f.pos.x;
    cp.y = cp.y + f.pos.y;
    cp.z = cp.z + f.pos.z;
    d.x = cp.x - c->x;
    d.y = cp.y - c->y;
    d.z = cp.z - c->z;
    f32 len = sqrt(PSVECDotProduct((const Vec*)&d, (const Vec*)&d));
    r = 0.2f + (-len + r);
    if (len < 0.01f) {
        if (debug) {
            DebugPrint("-collide_explicit_sphere_box: delta_length = %f", len);
        }
        RigidBody* rb = (RigidBody*)((BoxShape*)q)->owner;
        if (rb) {
            SphScale(&d.x, &((RigidBody*)rb)->vel.x, -1.0f);
            len = PSVECMag((const Vec*)&d.x);
            if (debug) {
                DebugPrint("tunneling: %1.2f", len);
            }
            if (len < 4.4444447f) {
                if (debug) {
                    DebugPrint("too slow");
                }
                return 0;
            }
            r = 0.254f;
            if (len < 0.01f) {
                return 0;
            }
        } else if (rb) {
            fn_802E317C("volume: explicit_sphere_box method: code should never get here");
            RVec3 v;
            rb->VelAt(&v, c);
            MulAdd(&cp.x, &c->x, &v.x, 0.025025027f);
            {
                l.x = cp.x - f.pos.x;
                l.y = cp.y - f.pos.y;
                l.z = cp.z - f.pos.z;
                f32 x = Dot3(l.x, f.rot.x.x, l.y, f.rot.x.y, l.z, f.rot.x.z);
                f32 y = Dot3(l.x, f.rot.y.x, l.y, f.rot.y.y, l.z, f.rot.y.z);
                f32 z = Dot3(l.x, f.rot.z.x, l.y, f.rot.z.y, l.z, f.rot.z.z);
                l.x = x;
                l.y = y;
                l.z = z;
            }
            if (debug) {
                DebugPrint("cesb: cp1: %f, %f, %f R:(%f, %f, %f)", l.x, l.y, l.z, LoadF(&ext->x), LoadF(&ext->y), LoadF(&ext->z));
            }
            ClampToBox(&l, ext);
            RVec3 back;
            MulVec(&back, &l, &f);
            back.x = back.x + f.pos.x;
            back.y = back.y + f.pos.y;
            back.z = back.z + f.pos.z;
            if (debug) {
                DebugPrint("backing up to %f, %f, %f", back.x, back.y, back.z);
            }
            d.x = back.x - c->x;
            d.y = back.y - c->y;
            d.z = back.z - c->z;
            len = PSVECMag((const Vec*)&d.x);
            if (len < 0.01f) {
                if (debug) {
                    DebugPrint("-collide_explicit_sphere_box: (2) delta_length = %f", len);
                }
                return 0;
            }
            r = 0.254f;
        } else {
            return 0;
        }
    }
    if (r > 0.0f) {
        RVec3 n;
        f32 k = -1.0f / len;
        n.x = d.x * k;
        n.y = d.y * k;
        n.z = d.z * k;
        if (debug) {
            DebugPrint("colliding! cylinder_box(%p, %p: %d)", p, q, ((CollShape*)p)->surface);
            RMtx* pf = ((CollShape*)p)->frame;
            DebugPrint("%f,%f,%f", pf->pos.x, pf->pos.y, pf->pos.z);
            DebugPrint("comp = %f!", r);
        }
        DispatchSphereContact(p, q, &cp, &n, 0, 0, r, 0.0f, 0.0f);
        if (debug) {
            DebugPrint("-collide_explicit_sphere_box: COLLIDE!");
        }
        return 1;
    }
    if (debug) {
        DebugPrint("-collide_explicit_sphere_box: MISS (compression = %f)", r);
    }
    return 0;
}

u32 BoxShape::vf50(void) {
    return (u32)this->frame; }

f32 lbl_8055A4C0 = 0.8f;           // 0.8, car-on-car friction

// Sphere p against box q (half extents 0x24..0x2C, bounding radius 0x30, end-cap flags at 0x34), the box
// optionally offset by `off` in its own frame. Clamps the sphere centre into the box (`dir`, a direction in box
// space, keeps the x face open when moving away from it); a centre fully inside is backed out along the
// relative velocity. Cars touching cars scrape with a friction scaled by how aligned they are.
static inline void Clip(f32* v, f32 e, u32* in, u32 bit) {
    if (*v > e) {
        *v = e;
    } else if (*v < -e) {
        *v = -e;
    } else {
        *in |= bit;
    }
}

// A tenth of a frame, as a one-element const array defined here: CollideSphereWithBox loads it like a global (velocity first,
// then the constant), and it sits at this spot of .sdata2 in retail. Name and array form unproven.
static const f32 kTenthStep[1] = {0.0016683352f};
// In-place vector rotation, the alias branch of the existing operation; helper name unproven.
static inline void RotatePointInPlace(RVec3* v, const RMtx* m) {
    f32 x = Dot3(v->x, m->rot.x.x, v->y, m->rot.x.y, v->z, m->rot.x.z);
    f32 y = Dot3(v->x, m->rot.y.x, v->y, m->rot.y.y, v->z, m->rot.y.z);
    f32 z = Dot3(v->x, m->rot.z.x, v->y, m->rot.z.y, v->z, m->rot.z.z);
    v->x = x;
    v->y = y;
    v->z = z;
}

int CollideSphereWithBox(u8* p, u8* q, const RVec3* off, const RVec3* dir) {
    RMtx f;
    RVec3 w;
    RVec3 cp;
    RVec3 l;
    RVec3 c;
    RVec3 va;
    RVec3 vb;
    RVec3 rv;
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
        const Vec* qpos = (const Vec*)(VE(q)->v50() + 0x24);
        d2 = PSVECSquareDistance((const Vec*)&((SphereShape*)p)->f34, qpos);
    } else {
        RMtx* m = (RMtx*)VE(q)->v50();
        MulVec(&w, off, m);
        w.x = w.x + m->pos.x;
        w.y = w.y + m->pos.y;
        w.z = w.z + m->pos.z;
        d2 = PSVECSquareDistance((const Vec*)(p + 0x34), (const Vec*)&w);
    }
    f32 rr = LoadF(&((BoxShape*)q)->radius) + LoadF(&((SphereShape*)p)->radius);
    if (d2 > rr * rr) {
        return 0;
    }
    f = *(RMtx*)VE(q)->v50();
    if (off) {
        MulVec(&o, off, &f);
        f.pos.x = f.pos.x + o.x;
        f.pos.y = f.pos.y + o.y;
        f.pos.z = f.pos.z + o.z;
    }
    RigidBody* pb = (RigidBody*)((SphereShape*)p)->owner;
    RigidBody* qb = (RigidBody*)((BoxShape*)q)->owner;
    u32 caps;
    u32 in = 0;
    c.x = ((SphereShape*)p)->f34;
    c.y = ((SphereShape*)p)->f38;
    c.z = ((SphereShape*)p)->f3C;
    l.x = c.x - f.pos.x;
    l.y = c.y - f.pos.y;
    l.z = c.z - f.pos.z;
    RotatePointInPlace(&l, &f);
    if (!dir || l.x * dir->x > 0.0f || (f32)__fabs(dir->y) > LoadF(&((BoxShape*)q)->half.y)) {
        f32* localX = &l.x;
        Clip(localX, ((BoxShape*)q)->half.x, &in, 1);
    }
    Clip(&l.y, ((BoxShape*)q)->half.y, &in, 2);
    caps = ((BoxShape*)q)->a34;
    if ((caps & 1) && l.z > LoadF(&((BoxShape*)q)->half.z)) {
        return 0;
    }
    if ((caps & 2) && l.z < -((BoxShape*)q)->half.z) {
        return 0;
    }
    Clip(&l.z, ((BoxShape*)q)->half.z, &in, 4);
    if (in == 7) {
        if (pb) {
            pb->VelAt(&va, &c);
        } else {
            va.x = 0.0f;
            va.y = 0.0f;
            va.z = 0.0f;
        }
        if (qb) {
            qb->VelAt(&vb, &c);
        } else {
            vb.x = 0.0f;
            vb.y = 0.0f;
            vb.z = 0.0f;
        }
        rv.x = va.x - vb.x;
        rv.y = va.y - vb.y;
        rv.z = va.z - vb.z;
        back.x = c.x + rv.x * kTenthStep[0];
        back.y = c.y + rv.y * kTenthStep[0];
        back.z = c.z + rv.z * kTenthStep[0];
        dd.x = f.pos.x - c.x;
        dd.y = f.pos.y - c.y;
        dd.z = f.pos.z - c.z;
        if (PSVECDotProduct((const Vec*)&dd, (const Vec*)&rv) > 0.001f) {
            ToBoxSpace(&l, &back, &f);
        }
    }
    MulVec(&cp, &l, &f);
    cp.x = cp.x + f.pos.x;
    cp.y = cp.y + f.pos.y;
    cp.z = cp.z + f.pos.z;
    d.x = cp.x - c.x;
    d.y = cp.y - c.y;
    d.z = cp.z - c.z;
    f32 len = sqrt(PSVECDotProduct((const Vec*)&d, (const Vec*)&d));
    if (len < 0.05f) {
        return 0;
    }
    comp = 0.2f + (-len + LoadF(&((SphereShape*)p)->radius));
    fq = 0.0f;
    if (comp > fq) {
        fp = fq;
        k = -1.0f / len;
        n.x = d.x * k;
        n.y = d.y * k;
        n.z = d.z * k;
        if (qb && pb) {
            u32 qf = ((BoxShape*)q)->x1C;
            u32 pf = ((SphereShape*)p)->x1C;
            u32 mask = ((~(qf ^ pf) >> 2 & 1) ? 2 : 0) | 1;
            bool qa = (qf & mask) != 0;
            bool pa = (pf & mask) != 0;
            if ((qa && IsCarObj((u8*)pb)) || (pa && IsCarObj((u8*)qb))) {
                fr = lbl_8055A4C0;
                t = 2.8f * (PSVECDotProduct((const Vec*)&pb->mtx.rot.z, (const Vec*)&qb->mtx.rot.z) - 0.5f);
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
            DispatchSphereContact(p, q, &cp, &n, 0, 0, comp, fp, fq);
        } else {
            SphScale(&n.x, &n.x, -1.0f);
            DispatchSphereContact(q, p, &cp, &n, 0, 0, comp, fq, fp);
        }
        return 1;
    }
    return 0;
}

// Sphere p against ring q (major radius 0x24, tube radius 0x28): in ring space, within the slab, the
// nearest point of the ring's centre circle gives the contact.
int CollideSphereRing(u8* p, u8* q) {
    RVec3 l;
    RVec3 a;
    RVec3 n;
    RVec3 w;
    RVec3 nw;
    RMtx* f = ((CollShape*)q)->frame;
    l.x = ((SphereShape*)p)->f34 - f->pos.x;
    l.y = ((SphereShape*)p)->f38 - f->pos.y;
    l.z = ((SphereShape*)p)->f3C - f->pos.z;
    f32 x = Dot3(l.x, f->rot.x.x, l.y, f->rot.x.y, l.z, f->rot.x.z);
    f32 y = Dot3(l.x, f->rot.y.x, l.y, f->rot.y.y, l.z, f->rot.y.z);
    f32 z = Dot3(l.x, f->rot.z.x, l.y, f->rot.z.y, l.z, f->rot.z.z);
    l.x = x;
    l.y = y;
    l.z = z;
    f32 rs = ((SphereShape*)p)->radius;
    f32 R = ((RingVol*)q)->inner;
    f32 tr = ((RingVol*)q)->ring;
    if (l.z < rs + tr && l.z > -(rs + tr)) {
        f32 dist = (f32)sqrt(Sq(l.x) + Sq(l.y));
        f32 pen = (rs + tr) - FAbs(dist - R);
        if (pen > 0.0f) {
            if (dist > R + tr) {
                f32 k = (dist - rs) / dist;
                a.x = l.x * k;
                a.y = l.y * k;
                a.z = l.z * k;
            } else if (dist < R - tr) {
                f32 k = (dist + rs) / dist;
                a.x = l.x * k;
                a.y = l.y * k;
                a.z = l.z * k;
            } else {
                a = l;
            }
            a.z = 0.0f;
            n.x = l.x - a.x;
            n.y = l.y - a.y;
            n.z = l.z - a.z;
            PSVECNormalize((const Vec*)&n.x, (Vec*)&n.x);
            a.z = l.z;
            RMtx* m = ((CollShape*)q)->frame;
            MulVec(&w, &a, m);
            w.x += m->pos.x;
            w.y += m->pos.y;
            w.z += m->pos.z;
            MulVec(&nw, &n, ((CollShape*)q)->frame);
            DispatchSphereContact(p, q, &w, &nw, 0, 0, pen, 0.0f, 0.0f);
            return 1;
        }
    }
    return 0;
}

// Capsule (q: frame at 0xC with axis at 0x18 and centre at 0x24, half length 0x28, radius 0x24):
// the cylinder test, then a sphere test at each end.

int CollideSphereCapsule(u8* p, u8* c, u8* q, f32 r) {
    RMtx* m;
    f32 h;
    PVec3A a;
    PVec3A b;
    PVec3A axis;
    PVec3A org;
    f32 rad;
    int hit;
    if (CollideSphereTubeSide(p, (f32*)c, q, r)) {
        return 1;
    }
    m = ((CollShape*)q)->frame;
    h = LoadF(&((TubeShape*)q)->half);
    axis = *(PVec3A*)&m->rot.z;
    org = *(PVec3A*)&m->pos;
    rad = LoadF(&((TubeShape*)q)->rad);
    MulAdd(a.v, org.v, axis.v, h);
    MulAdd(b.v, org.v, axis.v, -h);
    hit = 0;
    hit = (hit | CollideSpheresAt(p, (f32*)c, q, a.v, 0, 0, r, rad)) != 0;
    hit = (hit | CollideSpheresAt(p, (f32*)c, q, b.v, 0, 0, r, rad)) != 0;
    return hit;
}

void fn_8019CE3C(u8* p, u32 a) { CollideSphereCapsule(p, (u8*)&((SphereShape*)p)->f34, (u8*)a, ((SphereShape*)p)->radius); }


// Sets flat sphere q's radius from how edge-on it is to sphere p, then collides them.
void CollideSphereFlatSphere(u8* p, u8* q) {
    f32* c = &((SphereShape*)p)->f34;
    f32 d[3];
    d[0] = c[0] - ((FlatSphereShape*)q)->f34;
    d[1] = c[1] - ((FlatSphereShape*)q)->f38;
    d[2] = c[2] - ((FlatSphereShape*)q)->f3C;
    f32 sq = PSVECSquareDistance((const Vec*)c, (const Vec*)(q + 0x34));
    f32 r;
    if (sq > 0.1f) {
        f32 inv = 1.0f / (f32)sqrt(sq);
        d[0] *= inv;
        d[1] *= inv;
        d[2] *= inv;
        f32 k = (f32)__fabs(PSVECDotProduct((const Vec*)d, (const Vec*)&((CollShape*)q)->frame->rot.y));
        r = ((FlatSphereShape*)q)->across + k * (((FlatSphereShape*)q)->along - ((FlatSphereShape*)q)->across);
    } else {
        f32 b = ((FlatSphereShape*)q)->along;
        f32 a = ((FlatSphereShape*)q)->across;
        r = a > b ? a : b;
    }
    ((FlatSphereShape*)q)->radius = r;
    CollideSphereSphere(p, q, 0, 0);
}


// Sets flat sphere q's radius from how edge-on it is to p, then collides them.
void CollideTubeFlatSphere(u8* p, u8* q) {
    u8* f = ((u8*&)((CollShape*)p)->frame);
    f32 d[3];
    d[0] = ((RMtx*)f)->pos.x - ((FlatSphereShape*)q)->f34;
    d[1] = ((RMtx*)f)->pos.y - ((FlatSphereShape*)q)->f38;
    d[2] = ((RMtx*)f)->pos.z - ((FlatSphereShape*)q)->f3C;
    f32 sq = PSVECSquareDistance((const Vec*)&((RMtx*)f)->pos, (const Vec*)(q + 0x34));
    f32 r;
    if (sq > 0.1f) {
        f32 inv = 1.0f / (f32)sqrt(sq);
        d[0] *= inv;
        d[1] *= inv;
        d[2] *= inv;
        f32 c = (f32)__fabs(PSVECDotProduct((const Vec*)d, (const Vec*)&((CollShape*)q)->frame->rot.y));
        r = ((FlatSphereShape*)q)->across + c * (((FlatSphereShape*)q)->along - ((FlatSphereShape*)q)->across);
    } else {
        f32 b = ((FlatSphereShape*)q)->along;
        f32 a = ((FlatSphereShape*)q)->across;
        r = a > b ? a : b;
    }
    ((FlatSphereShape*)q)->radius = r;
    fn_8019CE3C(q, (u32)p);
}

void fn_801A1F44(RVec3* out, u8* q);

// Sets flat sphere p's radius from how edge-on it is to box q, then collides them.
void CollideFlatSphereBox(u8* p, u8* q, const RVec3* a, const RVec3* b) {
    RVec3 c;
    fn_801A1F44(&c, q);
    f32 d[3];
    d[0] = c.x - ((FlatSphereShape*)p)->f34;
    d[1] = c.y - ((FlatSphereShape*)p)->f38;
    d[2] = c.z - ((FlatSphereShape*)p)->f3C;
    f32 sq = PSVECSquareDistance((const Vec*)&c, (const Vec*)(p + 0x34));
    f32 r;
    if (sq > 0.1f) {
        f32 inv = 1.0f / (f32)sqrt(sq);
        d[0] *= inv;
        d[1] *= inv;
        d[2] *= inv;
        f32 k = (f32)__fabs(PSVECDotProduct((const Vec*)d, (const Vec*)&((CollShape*)p)->frame->rot.y));
        r = ((FlatSphereShape*)p)->across + k * (((FlatSphereShape*)p)->along - ((FlatSphereShape*)p)->across);
    } else {
        f32 hi = ((FlatSphereShape*)p)->along;
        f32 lo = ((FlatSphereShape*)p)->across;
        r = lo > hi ? lo : hi;
    }
    ((FlatSphereShape*)p)->radius = r;
    CollideSphereWithBox(p, q, a, b);
}

// Flat sphere s takes a radius between its min (0x54) and max (0x58) by how edge-on it is to c.
static inline void FlatRadius(u8* s, const f32* cp) {
    const f32* c = cp;
    f32 d[3];
    f32 r;
    d[0] = c[0] - ((FlatSphereShape*)s)->f34;
    d[1] = c[1] - ((FlatSphereShape*)s)->f38;
    d[2] = c[2] - ((FlatSphereShape*)s)->f3C;
    f32 sq = PSVECSquareDistance((const Vec*)c, (const Vec*)(s + 0x34));
    if (sq > 0.1f) {
        f32 inv = 1.0f / (f32)sqrt(sq);
        d[0] *= inv;
        d[1] *= inv;
        d[2] *= inv;
        f32 k = (f32)__fabs(PSVECDotProduct((const Vec*)d, (const Vec*)&((FlatSphereShape*)s)->frame->rot.y));
        r = ((FlatSphereShape*)s)->across + k * (((FlatSphereShape*)s)->along - ((FlatSphereShape*)s)->across);
    } else {
        f32 hi = ((FlatSphereShape*)s)->along;
        f32 lo = ((FlatSphereShape*)s)->across;
        r = lo > hi ? lo : hi;
    }
    ((FlatSphereShape*)s)->radius = r;
}

// Sets both flat spheres' radii from how edge-on they are to each other, then collides them.
void CollideFlatSpheres(u8* p, u8* q) {
    FlatRadius(p, &((SphereShape*)q)->f34);
    FlatRadius(q, &((SphereShape*)p)->f34);
    CollideSphereSphere(p, q, 0, 0);
}

// Sets flat sphere p's radius from how edge-on it is to ring q, then collides them.
void CollideFlatSphereRing(u8* p, u8* q) {
    f32* c = &((CollShape*)q)->frame->pos.x;
    f32 d[3];
    d[0] = c[0] - ((FlatSphereShape*)p)->f34;
    d[1] = c[1] - ((FlatSphereShape*)p)->f38;
    d[2] = c[2] - ((FlatSphereShape*)p)->f3C;
    f32 sq = PSVECSquareDistance((const Vec*)c, (const Vec*)(p + 0x34));
    f32 r;
    if (sq > 0.1f) {
        f32 inv = 1.0f / (f32)sqrt(sq);
        d[0] *= inv;
        d[1] *= inv;
        d[2] *= inv;
        f32 k = (f32)__fabs(PSVECDotProduct((const Vec*)d, (const Vec*)&((CollShape*)p)->frame->rot.y));
        r = ((FlatSphereShape*)p)->across + k * (((FlatSphereShape*)p)->along - ((FlatSphereShape*)p)->across);
    } else {
        f32 b = ((FlatSphereShape*)p)->along;
        f32 a = ((FlatSphereShape*)p)->across;
        r = a > b ? a : b;
    }
    ((FlatSphereShape*)p)->radius = r;
    CollideSphereRing(p, q);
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
    if (nn > 0.0000010000001f) {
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

// Complete actual midpoint; original operation boundary and name unproven.
static inline void BuildTubeContactPoint(RVec3& out, const RVec3& a, const RVec3& b) {
    f32 x = a.x + b.x;
    f32 y = a.y + b.y;
    f32 z = a.z + b.z;
    out.x = x / 2.0f;
    out.y = y / 2.0f;
    out.z = z / 2.0f;
}

int CollideTubes(u8* p, u8* q, int clamp, u8* who) {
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
    RVec3 at;
    RVec3 nrm;
    f32 s;
    f32 t;
    ca = ((CollShape*)p)->frame->pos;
    cb = ((CollShape*)q)->frame->pos;
    da = ((CollShape*)p)->frame->rot.z;
    db = ((CollShape*)q)->frame->rot.z;
    d.x = cb.x - ca.x;
    d.y = cb.y - ca.y;
    d.z = cb.z - ca.z;
    PSVECCrossProduct((const Vec*)&da.x, (const Vec*)&db.x, (Vec*)&n.x);
    f32 nn = PSVECDotProduct((const Vec*)&n.x, (const Vec*)&n.x);
    f32 la = ((TubeShape*)p)->half;
    f32 lb = ((TubeShape*)q)->half;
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
        s = PSVECDotProduct((const Vec*)&da.x, (const Vec*)&w.x);
        w.x = mid.x - cb.x;
        w.y = mid.y - cb.y;
        w.z = mid.z - cb.z;
        t = PSVECDotProduct((const Vec*)&db.x, (const Vec*)&w.x);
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
    f32 dist = PSVECMag((const Vec*)&diff.x);
    if ((f32)__fabs(dist) <= __float_epsilon[0]) {
        return 0;
    }
    f32 rb = ((TubeShape*)q)->rad;
    f32 ra = ((TubeShape*)p)->rad;
    f32 pen = ra + rb - dist;
    if (pen < 0.0f) {
        return 0;
    }
    BuildTubeContactPoint(at, pa, pb);
    SphScale(&nrm.x, &diff.x, -1.0f / dist);
    DispatchSphereContact(who ? who : p, q, (const RVec3*)&at.x, &nrm, 0, 0, pen, 0.0f, 0.0f);
    return 1;
}

// Tube p vs q: the cylinder first, then both end caps as spheres.
int fn_8019DAB0(u8* p, u8* q) {
    bool hit = false;
    hit |= CollideTubes(p, q, 0, 0);
    if (hit) {
        return 1;
    }
    RMtx* m;
    f32 h;
    PVec3A a;
    PVec3A b;
    PVec3A dir;
    PVec3A mid;
    f32 r;
    m = ((CollShape*)p)->frame;
    h = LoadF(&((TubeShape*)p)->half);
    dir = *(PVec3A*)&m->rot.z;
    mid = *(PVec3A*)&m->pos;
    r = LoadF(&((TubeShape*)p)->rad);
    MulAdd(a.v, mid.v, dir.v, h);
    MulAdd(b.v, mid.v, dir.v, -h);
    hit |= CollideSphereTubeSide(p, a.v, q, r);
    hit |= CollideSphereTubeSide(p, b.v, q, r);
    return hit;
}

// Capsule p against capsule q: bounding spheres, then the axis segments, then p's end spheres.
int CollideCapsuleCapsule(u8* p, u8* q) {
    PVec3A d;
    PVec3A a;
    PVec3A b;
    PVec3A axis;
    PVec3A org;
    u8* fq = ((u8*&)((CollShape*)q)->frame);
    u8* fp = ((u8*&)((CollShape*)p)->frame);
    d.v[0] = ((RMtx*)fp)->pos.x - ((RMtx*)fq)->pos.x;
    d.v[1] = ((RMtx*)fp)->pos.y - ((RMtx*)fq)->pos.y;
    d.v[2] = ((RMtx*)fp)->pos.z - ((RMtx*)fq)->pos.z;
    f32 rq = VE(q)->v3C();
    f32 rp = VE(p)->v3C();
    f32 r = rp + rq;
    f32 r2 = r * r;
    if (PSVECDotProduct((const Vec*)d.v, (const Vec*)d.v) < r2) {
        bool hit = false;
        hit |= fn_8019DAB0(p, q);
        if (hit) {
            return 1;
        }
        RMtx* m = ((CollShape*)p)->frame;
        f32 h = LoadF(&((TubeShape*)p)->half);
        axis = *(PVec3A*)&m->rot.z;
        org = *(PVec3A*)&m->pos;
        f32 rad = LoadF(&((TubeShape*)p)->rad);
        MulAdd(a.v, org.v, axis.v, h);
        MulAdd(b.v, org.v, axis.v, -h);
        hit |= CollideSphereCapsule(p, (u8*)a.v, q, rad);
        if (hit) {
            return 1;
        }
        hit |= CollideSphereCapsule(p, (u8*)b.v, q, rad);
        return hit;
    }
    return 0;
}

f32 TubeBase::Radius(void) {
    return this->rad + this->half; }


// Ray from + t*dir against the sphere (c, r): the nearer hit if it lies in [0, *t), with its normal.
int IntersectRaySphere(const f32* from, const f32* dir, f32* t, f32* n, const f32* c, f32 r) {
    PVec3A m;
    m.v[0] = from[0] - c[0];
    m.v[1] = from[1] - c[1];
    m.v[2] = from[2] - c[2];
    f32 b = 2.0f * PSVECDotProduct((const Vec*)m.v, (const Vec*)dir);
    f32 mm = PSVECDotProduct((const Vec*)m.v, (const Vec*)m.v);
    f32 disc = b * b - 4.0f * (mm - r * r);
    if (disc > 1e-5f) {
        f32 t0 = 0.5f * (-b - (f32)sqrt(disc));
        if (t0 >= 0.0f && t0 < *t) {
            *t = t0;
            n[0] = m.v[0] + dir[0] * t0;
            n[1] = m.v[1] + dir[1] * t0;
            n[2] = m.v[2] + dir[2] * t0;
            f32 len = PSVECMag((const Vec*)n);
            f32 k = 0.0001f;
            f32 inv = 1.0f / (k > len ? k : len);
            n[0] *= inv;
            n[1] *= inv;
            n[2] *= inv;
            return 1;
        }
    }
    return 0;
}

// Impulse magnitude for a contact at `at` with normal n on a body (centre of mass com, inverse inertia
// iinv, mass, restitution e) moving at v: -(1 + e) v.n / (1/mass + n.((iinv (r x n)) x r)), capped.
f32 CalculateContactImpulse(const u8* com, const RVec3* v, const u8* iinv, const RVec3* at, const f32* n, f32 mass, f32 e) {
    RVec3 vel;
    PVec3A r;
    PVec3A nn;
    PVec3A un;
    RVec3 rn;
    RVec3 t;
    PVec3A u;
    f32 rx = at->x - ((RVec3*)com)->x;
    f32 ry = at->y - ((RVec3*)com)->y;
    f32 rz = at->z - ((RVec3*)com)->z;
    f32 vz, vy, vx;
    vx = v->x;
    vy = v->y;
    vz = v->z;
    vel.x = vx;
    vel.y = vy;
    vel.z = vz;
    r.v[0] = rx;
    r.v[1] = ry;
    r.v[2] = rz;
    nn = *(const PVec3A*)n;
    if (PSVECDotProduct((const Vec*)&vel, (const Vec*)n) < 0.0f) {
        un = nn;
        PSVECNormalize((const Vec*)un.v, (Vec*)un.v);
        PSVECCrossProduct((const Vec*)r.v, (const Vec*)un.v, (Vec*)&rn);
        MulVec(&t, &rn, (const RMtx*)iinv);
        PSVECCrossProduct((const Vec*)&t, (const Vec*)r.v, (Vec*)u.v);
        f32 denom = 1.0f / mass + PSVECDotProduct((const Vec*)un.v, (const Vec*)u.v);
        if ((f32)__fabs(denom) > 1e-7f) {
            f32 j = (-(1.0f + e) * PSVECDotProduct((const Vec*)&vel, (const Vec*)un.v)) / denom;
            f32 cap = 100000.0f;
            cap = cap < j ? cap : j;
            return cap;
        }
    }
    return 0.0f;
}

extern f32 __float_epsilon[];       // FLT_EPSILON

// Clips the ray parameter range [*tmin, *tmax] against the slab |o + t*d| <= r.
int ClipRayToSlab(f32* tmin, f32* tmax, f32 o, f32 d, f32 r) {
    if ((f32)__fabs(d) <= __float_epsilon[0]) {
        if (o < -r || o > r) {
            return 0;
        }
        return 1;
    }
    f32 t2 = (-r - o) / d;
    f32 t1 = (r - o) / d;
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
int IntersectRayBox(const RVec3* from, const RVec3* dir, f32* t, const RMtx* m, f32 hx, f32 hy, f32 hz) {
    RVec3 lp;
    RVec3 ld;
    f32 tmin;
    f32 tmax;
    lp.x = from->x - m->pos.x;
    lp.y = from->y - m->pos.y;
    lp.z = from->z - m->pos.z;
    {
        f32 x = Dot3(lp.x, m->rot.x.x, lp.y, m->rot.x.y, lp.z, m->rot.x.z);
        f32 y = Dot3(lp.x, m->rot.y.x, lp.y, m->rot.y.y, lp.z, m->rot.y.z);
        f32 z = Dot3(lp.x, m->rot.z.x, lp.y, m->rot.z.y, lp.z, m->rot.z.z);
        lp.x = x;
        lp.y = y;
        lp.z = z;
    }
    MulVecT(&ld, dir, m);
    tmin = -1e8f;
    tmax = 1e8f;
    if (ClipRayToSlab(&tmin, &tmax, lp.x, ld.x, hx) && ClipRayToSlab(&tmin, &tmax, lp.y, ld.y, hy) &&
        ClipRayToSlab(&tmin, &tmax, lp.z, ld.z, hz) && tmin < *t) {
        *t = tmin;
        return 1;
    }
    return 0;
}

// One box half-axis: direction and extent.
struct BoxAxis {
    PVec3A dir;
    f32 ext;
};

// Frame of one box edge: the two cross axes, the edge axis and the edge centre.
struct EdgeFrame {
    RVec3 a;
    RVec3 b;
    RVec3 axis;
    RVec3 pos;
};

u8 lbl_80435020[0x30];  // scratch tube volume for box edges

// p against box q's edges: the four edges along each of q's x and z axes are tested as tubes of
// radius 0.75 inset by that radius.
}
extern "C" {

// Helper name unproven.
static inline BoxAxis& BoxHalfAxisAt(BoxAxis* axes, u32 index) { return axes[index]; }

int CollideTubeBoxEdges(u8* p, u8* q) {
    TubeShape* t;
    RMtx fr = *(RMtx*)VE(q)->v50();
    const f32 halfX = LoadF(&((BoxShape*)q)->half.x);
    const f32 halfY = LoadF(&((BoxShape*)q)->half.y);
    const f32 halfZ = LoadF(&((BoxShape*)q)->half.z);
    bool hit = false;
    BoxAxis ax[3] = {0};
    ax[0].dir = *(PVec3A*)&fr.rot.x.x;
    ax[0].ext = halfX;
    ax[1].dir = *(PVec3A*)&fr.rot.y.x;
    ax[1].ext = halfY;
    ax[2].dir = *(PVec3A*)&fr.rot.z.x;
    ax[2].ext = halfZ;
    int i;
    for (i = 0; i < 3; i++) {
        if (i == 1) {
            continue;
        }
        EdgeFrame e;
        BoxAxis* aa = &ax[(i + 1) % 3];
        BoxAxis* ab = &ax[(i + 2) % 3];
        int j;
        BoxAxis& ai = BoxHalfAxisAt(ax, i);
        e.axis.x = ai.dir.v[0];
        e.axis.y = ai.dir.v[1];
        e.axis.z = ai.dir.v[2];
        e.a.x = aa->dir.v[0];
        e.a.y = aa->dir.v[1];
        e.a.z = aa->dir.v[2];
        e.b.x = ab->dir.v[0];
        e.b.y = ab->dir.v[1];
        e.b.z = ab->dir.v[2];
        for (j = 0; j < 4; j++) {
            e.pos = fr.pos;
            f32 k = (aa->ext - 0.75f) * ((j & 1) ? -1.0f : 1.0f);
            e.pos.x += aa->dir.v[0] * k;
            e.pos.y += aa->dir.v[1] * k;
            e.pos.z += aa->dir.v[2] * k;
            k = (ab->ext - 0.75f) * ((j & 2) ? -1.0f : 1.0f);
            e.pos.x += ab->dir.v[0] * k;
            e.pos.y += ab->dir.v[1] * k;
            e.pos.z += ab->dir.v[2] * k;
            t = new (lbl_80435020) TubeShape(((BoxShape*)q)->owner, (const RMtx*)&e, LoadF(&((BoxShape*)q)->stiff),
                                             LoadF(&((BoxShape*)q)->skin), 0.75f, LoadF(&ai.ext));
            hit |= CollideTubes((u8*)t, p, 1, q);
        }
    }
    return hit;
}

// Capsule p against q: the point of p's axis nearest q's centre (clamped to +-half length 0x28) is
// tested as a sphere of p's radius; types 0x73 / 0x74 take CollideTubeBoxEdges instead.
// Body type ids (0x20 of a body); the two values here take the edge-tube test.
enum SphBodyType { SPH_TYPE_73 = 0x73, SPH_TYPE_74 = 0x74 };

int CollideTubeWithBox(u8* p, u8* q) {
    if ((SphBodyType)((CollShape*)p)->surface == SPH_TYPE_73 || (SphBodyType)((CollShape*)p)->surface == SPH_TYPE_74) {
        return CollideTubeBoxEdges(p, q);
    }
    RMtx oq;
    RMtx fp;
    RVec3 c;
    RVec3 d;
    oq = *(RMtx*)VE(q)->v50();
    fp = *((CollShape*)p)->frame;
    c = fp.pos;
    d.x = c.x - oq.pos.x;
    d.y = c.y - oq.pos.y;
    d.z = c.z - oq.pos.z;
    f32 nh;
    f32 h = ((TubeShape*)p)->half;
    nh = -h;
    f32 s = -PSVECDotProduct((const Vec*)&fp.rot.z.x, (const Vec*)&d);
    f32 v = h < s ? h : s;
    v = v > nh ? v : nh;
    c.x = c.x + fp.rot.z.x * v;
    c.y = c.y + fp.rot.z.y * v;
    c.z = c.z + fp.rot.z.z * v;
    return CollideExplicitSphereBox(p, q, &c, 0, ((TubeShape*)p)->rad);
}

// Capsule p against q, with the centre offset kept for a debug view that is compiled out.
int fn_8019EA7C(u8* p, u8* q) {
    RMtx* fq = (RMtx*)VE(q)->v50();
    RMtx* fp = ((CollShape*)p)->frame;
    f32 x = fp->pos.x - fq->pos.x;
    f32 y = fp->pos.y - fq->pos.y;
    f32 z = fp->pos.z - fq->pos.z;
    RVec3 d(x, y, z);
    bool hit = false;
    hit |= CollideTubeWithBox(p, q);
    return hit;
}

void SwapQuadtreeNodeBytes(u8* tree, int i) {
#if !defined(__MWERKS__) && !defined(GAME_FILE_DATA_NEEDS_SWAP)
    return;  // PC: the little-endian quadtree is already native (see byteswap.h)
#endif
    u8* n = tree + i * 8;
    u8 t;
    t = n[0];
    n[0] = n[1];
    n[1] = t;
    t = n[2];
    n[2] = n[3];
    n[3] = t;
    t = n[4];
    n[4] = n[5];
    n[5] = t;
    t = n[6];
    n[6] = n[7];
    n[7] = t;
    if (*(u16*)(n + 4)) {
        for (int k = 0; k < 4; k++) {
            SwapQuadtreeNodeBytes(tree, *(u16*)(n + 4) + k);
        }
    }
}

void CollShape::vf1C(void) {
    u8* o = ((u8*&)this->owner);
    if (o) {
        VE(o)->v48();
    }
}

void CollShape::vf20(void* a, const RVec3* b, const RVec3* c, int d, const RVec3* e, void* f, f32 g) {
    if (owner) {
        ((RigidBody*)owner)->Push(this, a, b, c, d, e, f, g);
    } else if (data) {
        fn_801A4A10(data, c, f, b);
    }
}

// Forwards an impulse notice (RigidBody::Push records the shape) to the owner's slot 0x4C, RigidBody::OnImpulse,
// with the same arguments (the call passes them through untouched in r4-r8).
void CollShape::vf24(const RVec3* v, const RVec3* at, int kind, void* c, void* by) {
    if (owner) {
        ((RigidBody*)owner)->OnImpulse(v, at, kind, c, by);
    }
}

void CollShape::vf2C(u8* q) {
    u8* p = (u8*)this;
    this->data = q;
    VE(p)->v34(q + 4);
}

void CollShape::vf34(RMtx* p_v) {
    u8* p = (u8*)this;
    this->frame = p_v; }

// Collision volume base constructor from file data (byte-swapped when `swap`).
CollShape::CollShape(u32 a, u32 swap) {
    u8* p = (u8*)this;
    if (swap) {
        SwapWordB((u8*)&this->type);
        SwapWordB((u8*)&this->stiff);
        SwapWordB((u8*)&this->skin);
        SwapWordB((u8*)&this->surface);
        SwapWordB((u8*)&this->x1C);
    }
    ((CollShape*)p)->data = (u8*)a;
    ((CollShape*)p)->owner = 0;
    ((CollShape*)p)->frame = (RMtx*)(a + 4);
}

// Sphere volume constructor from file data (byte-swapped when `swap`).
SphereShape::SphereShape(u32 a, u32 swap) : CollShape(a, swap) {
    if (swap) {
        SwapWordB((u8*)&this->radius);
        f32* w = (f32*)&this->center;
        for (int i = 0; i < 3; i++) {
            SwapWordB((u8*)&w[i]);
        }
        if (this->surface == 0x3EB) {
            this->radius += 3.35f;
        }
    }
    this->b4C = 0;
    this->f34 = 0.0f;
    this->f38 = 0.0f;
    this->f3C = 0.0f;
    this->f40 = 0.0f;
    this->f44 = 0.0f;
    this->f48 = 0.0f;
    this->f50 = 0.0f;
}

void fn_8019EECC(u8* p, RVec3* v) {
    v->x += ((CollVolume*)p)->offset.x;
    v->y += ((CollVolume*)p)->offset.y;
    v->z += ((CollVolume*)p)->offset.z;
}


struct CVolume {
    u8 pad0[0xC];
    RMtx* frame;  // offset 0xC
    u8 pad10[0x18];
    RVec3 local;    // offset 0x28
    RVec3 world;    // offset 0x34
};

// World centre = frame * local centre.
void SphereShape::vf0C(void) {
    CVolume* v = (CVolume*)this;
    RMtx* f = v->frame;
    MulVec(&v->world, &v->local, f);
    v->world.x = v->world.x + f->pos.x;
    v->world.y = v->world.y + f->pos.y;
    v->world.z = v->world.z + f->pos.z;
}

void SphereShape::vf28(void) {
    this->b4C = 0;
    this->f40 = 0.0f;
    this->f44 = 0.0f;
    this->f48 = 0.0f;
    this->f34 = 0.0f;
    this->f38 = 0.0f;
    this->f3C = 0.0f;
}

void fn_802E317C(const char* fmt, ...);

// Collides sphere `p` against volume `o` by its type tag.
void SphereShape::vf10(u8* o) {
    u8* p = (u8*)this;
    switch (((CollShape*)o)->type) {
    case 'RAGD':
        break;
    case 'FLSR':
        CollideSphereFlatSphere(p, o);
        break;
    case 'SPHR':
        CollideSphereSphere(p, o, 0, 0);
        break;
    case 'TUBE':
        fn_8019CE3C(p, (u32)o);
        break;
    case 'BOX ':
        CollideSphereWithBox(p, o, 0, 0);
        break;
    case 'GRUP':
        ((VGroup*)o)->v10(p);
        break;
    case 'RING':
        CollideSphereRing(p, o);
        break;
    case 'POLY':
        ((VGroup*)o)->v10(p);
        break;
    case 'PMSH':
        ((VGroup*)o)->v10(p);
        break;
    default:
        fn_802E317C("Unsupported collision type: Sphere-%x", ((CollShape*)o)->type);
        break;
    }
}

void SphereShape::vf14(void) {
    ResolveSphereGroundCollision((u8*)this, &this->f34, &this->f40, this->radius); }

int SphereShape::vf18(const RVec3* from, const RVec3* dir, f32* t, RVec3* n) {
    return IntersectRaySphere((const f32*)from, (const f32*)dir, t, (f32*)n, &this->f34, this->radius);
}

void SphereShape::vf38(RVec3* lo, RVec3* hi) const {
    RVec3 c;
    RVec3 e;
    f32 r = this->radius;
    e.x = r;
    e.y = r;
    e.z = r;
    c.x = this->f34;
    c.y = this->f38;
    c.z = this->f3C;
    MulAdd(&lo->x, &c.x, &e.x, -1.0f);
    MulAdd(&hi->x, &c.x, &e.x, 1.0f);
}

void SphereShape::vf4C(void) {
    f32 r = this->radius;
    r = r > 0.2f ? r : 0.2f;
    DrawDebugSphere((u8*)&this->f34, r, lbl_8055E598.value);
}

void DebugPrint(const char* fmt, ...);

// Collides flat sphere `p` against volume `o` by its type tag.
void FlatSphereShape::vf10(u8* o) {
    u8* p = (u8*)this;
    switch (((CollShape*)o)->type) {
    case 'RAGD':
        break;
    case 'FLSR':
        CollideFlatSpheres(p, o);
        break;
    case 'SPHR':
        CollideSphereFlatSphere(o, p);
        break;
    case 'TUBE':
        CollideTubeFlatSphere(o, p);
        break;
    case 'BOX ':
        CollideFlatSphereBox(p, o, 0, 0);
        break;
    case 'GRUP':
    case 'POLY':
        ((VGroup*)o)->v10(p);
        break;
    case 'RING':
        CollideFlatSphereRing(p, o);
        break;
    default: {
        char tag[5] = "fooo";
        *(s32*)tag = ((CollShape*)o)->type;
        DebugPrint("flatsphere: Can't collide with type %s", tag);
        break;
    }
    }
}

void FlatSphereShape::vf14(void) {}

// Complete vertical point correction; original helper boundary and name unproven.
static inline void SetAttachedSphereY(f32* out, f32 relativeY, f32 radius, f32 attachmentHeight) {
    *out = relativeY + (0.06f + radius + attachmentHeight);
}

// Nothing calls this, so the linker stripped it. It must exist: it is where SphereShape's inline destructor comes out.
// The parameters are a guess (SphereShape's own).
AttachedSphereShape::AttachedSphereShape(u32 data, u32 swap) : SphereShape(data, swap) {}

// Re-centres the sphere on its attachment (offset by 0x58 / lift), then refreshes it.
void AttachedSphereShape::vf0C(void) {
    u8* p = (u8*)this;
    u8* m = this->attach;
    PVec3A t = *(PVec3A*)(m + 0x30);
    const RVec3& ownerOffset = this->owner->offset;
    // Express the attachment point relative to its owner's origin.
    t.v[0] = t.v[0] - ownerOffset.x;
    t.v[1] = t.v[1] - ownerOffset.y;
    t.v[2] = t.v[2] - ownerOffset.z;
    // Apply the attachment lift and the sphere's actual lateral offset.
    SetAttachedSphereY(&t.v[1], t.v[1], this->radius, F32(m, 0xC));
    t.v[0] = t.v[0] + this->f58;
    this->center.Set(t.v[0], t.v[1], t.v[2]);
    if (this->owner) {
        fn_8019EECC((u8*)this->owner, (RVec3*)&this->center);
    }
    ((SphereShape*)p)->SphereShape::vf0C();
}

// Projects v onto the plane of p's frame row 1 (the result feeds a debug view that is compiled out).
void AttachedSphereShape::vf24(const RVec3* v, const RVec3* at, int kind, void* ctx, void* by) {
    ((CollShape*)((u8*)this))->CollShape::vf24(v, at, kind, ctx, by);
    f32 d = -PSVECDotProduct((const Vec*)&this->frame->rot.y, (const Vec*)v);
    RMtx* f = this->frame;
    f32 x = v->x + f->rot.y.x * d;
    f32 y = v->y + f->rot.y.y * d;
    f32 z = v->z + f->rot.y.z * d;
    RVec3 c(x, y, z);
}

void AttachedSphereShape::vf14(void) {
    u8* p = (u8*)this; ((SphereShape*)p)->SphereShape::vf14(); }

// Box volume (half sizes hx, hy, hz): a sphere bounding the largest half size, then the box fields.
static inline f32 BoxBound(f32 hx, f32 hy, f32 hz) {  /* Helper name unproven */
    f32 big = hy > hz ? hy : hz;
    return hx > big ? hx : big;
}

BoxSphereShape::BoxSphereShape(const RMtx* m, const RVec3* c, CollVolume* o, f32 k, f32 skin, f32 a, f32 hx, f32 hy,
                               f32 hz)
    : SphereShape(o, m, k, skin, 0.5f * BoxBound(hx, hy, hz), *c) {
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

void BoxSphereShape::vf28(void) {
    u8* p = (u8*)this;
    ((SphereShape*)p)->SphereShape::vf28();
    for (int i = 0; i < 24; i++) {
        slip[i] = 0.0f;
    }
}

extern f32 gPhysicsTime;  // race time
extern "C" f32 fn_801E9DDC(u8* hint, f32 x, f32 z);  // returns f32 as in ground.cpp (its stored result forwards through frsp)
extern "C" void fn_801B3B24(u8* p, const RVec3* at, const RVec3* v);
extern "C" double fmod(double x, double y);
extern "C" double sin(double x);

// A box volume's per-corner slip accumulators.
struct BoxSlip {
    u8 pad0[0x64];  // offset 0x0
    RVec3 slip[8];  // offset 0x64
};

// The volume's owning body through a getter: its value is a late temporary, not a named local (vf14 registers).
static inline RigidBody* BodyOf(CollShape* s) { return (RigidBody*)s->owner; }  // name unproven
// The sphere radius through a getter: keeps it the second operand of the water-depth sum (vf14).
static inline f32 RadiusOf(const SphereShape* s) { return s->radius; }  // name unproven

// Box (half extents at 0x58) on the ground: each of the eight corners below the track height gets a spring
// impulse, clamped friction (with its own slip accumulator at 0x64) and the bounce event. In water (surface 7)
// the box floats instead: buoyancy from the submerged depth on a bobbing water line, and drag.
void BoxSphereShape::vf14(void) {
    RigidBody* rb = BodyOf(this);
    int i;
    RVec3 at;
    RVec3 pos;
    RVec3 nrm;
    RVec3 v;
    int surf;
    u8* p = (u8*)this;
    at.x = this->f34;
    at.y = this->f38;
    at.z = this->f3C;
    if (fn_801E9F08((u8*)rb->hint, &at.x, &pos, &nrm, &surf, SphAdd(1.5f, this->radius))) {
        if (surf == 7) {
            if (!this->b4C) {
                rb->VelAt(&v, &pos);
                fn_801B3B24(p, &pos, &v);
                this->b4C = 1;
            }
            this->f50 = pos.y;
        } else {
            this->b4C = 0;
            const RVec3* h = (const RVec3*)&half;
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
                MulVec(&w, (RVec3*)corners + i, m);
                w.x = w.x + m->pos.x;
                w.y = w.y + m->pos.y;
                w.z = w.z + m->pos.z;
                pos.x = w.x;
                pos.z = w.z;
                pos.y = fn_801E9DDC((u8*)rb->hint, w.x, w.z);
                d.x = pos.x - w.x;
                d.y = pos.y - w.y;
                d.z = pos.z - w.z;
                f32 depth = PSVECDotProduct((const Vec*)&d, (const Vec*)&nrm);
                f32* acc = &((BoxSlip*)p)->slip[i].x;
                if (depth > 0.0f) {
                    rb->VelAt(&vel, &w);
                    f32 vn = PSVECDotProduct((const Vec*)&vel, (const Vec*)&nrm);
                    vt.x = vel.x + nrm.x * -vn;
                    vt.y = vel.y + nrm.y * -vn;
                    vt.z = vel.z + nrm.z * -vn;
                    SphAddScaled(acc, acc, &vt.x, 0.016683351f);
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
                    f.x = AddScaledF(f.x, g, acc[0]);
                    f.y = f.y + acc[1] * g;
                    f.z = f.z + acc[2] * g;
                    f32 fm = PSVECMag((const Vec*)&f.x);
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
                    VE(p)->v1C(&imp, &w, surf, 0);
                    f32 b = CalculateContactImpulse((u8*)&rb->mtx.pos, &vel, (u8*)&rb->worldInvI, &w, &nrm.x, rb->mass, 0.0f);
                    if (b > 0.0f) {
                        fr.x = nrm.x * b;
                        fr.y = nrm.y * b;
                        fr.z = nrm.z * b;
                        f32 ww = 0.001f > depth ? 0.001f : depth;
                        VE(p)->v20(0, &fr, &w, surf, 0, 0, ww);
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
    if (this->b4C) {
        RVec3 bv;
        RVec3 drag;
        RVec3 up;
        f32 sub = this->f50 - this->f38 + RadiusOf(this);
        rb->VelAt(&bv, (RVec3*)&this->f34);
        f32 ph = fmod(this->f34 + Mul(6.2831855f, gPhysicsTime) / 2.0f, 6.2831854820251465);
        f32 s = sin(ph);
        sub += 0.0254f * (1.0f + s);
        if (sub > 0.0f) {
            f32 r = this->radius;
            f32 area = 3.1415927f * (r * r);
            f32 vol = 0.4f * (4.1887903f * r * (r * r));
            f32 speed = PSVECMag((const Vec*)&bv.x);
            f32 dk = -area * (500.0f + 10.0f * speed);
            drag.x = bv.x * dk;
            drag.y = bv.y * dk;
            drag.z = bv.z * dk;
            rb->AddForceAt(&drag, (RVec3*)&this->f34);
            f32 lift = 1000.0f + 0.1f * sub;
            sub = MinF(sub, Mul(2.0f, this->radius));
            up.y = 9.81f * (lift * (vol * sub));
            up.x = 0.0f;
            up.z = 0.0f;
            rb->AddForceAt(&up, (RVec3*)&this->f34);
        } else {
            this->b4C = 0;
        }
    }
}

void OffsetSphereShape::vf1C(void) {
    u8* p = (u8*)this; ((CollShape*)p)->CollShape::vf1C(); }

void OffsetSphereShape::vf28(void) {
    u8* p = (u8*)this;
    ((SphereShape*)p)->SphereShape::vf28();
    this->center.x = this->localOffset.x;
    this->center.y = this->localOffset.y;
    this->center.z = this->localOffset.z;
    this->b78 = 0;
}

SphereGroup::SphereGroup(const RMtx* a, CollVolume* b) : CollShape(a, b, 'GRUP', 0.0f, 0.0f) {
    this->f170 = 0.0f;
    this->f178 = 0.0f;
    this->f16C = 0.0f;
    this->f168 = 0.0f;
    this->f164 = 0.0f;
    ((u32&)this->count) = 0;
    ((u32&)this->child) = 0;
    this->f180 = -1;
}

SphereGroup::~SphereGroup(void) {
    for (int i = 0; i < this->count; i++) {
        delete ((SphGroupDel*)this)->vols[i];
    }
    delete (VDel*)this->child;
}

// Provisional original ownership: out-of-line destructors in retail function order.
OrientedBoxShape::~OrientedBoxShape(void) {}

void SphereGroup::vf0C(void) {
    VE(this->child)->v0C(); }

void UpdateSphereGroup(u8* p) {
    if (gPhysicsFrame != ((SphereGroup*)p)->f180) {
        ((SphereGroup*)p)->f180 = gPhysicsFrame;
        for (int i = 0; i < ((SphereGroup*)p)->count; i++) {
            ((SphGroup*)p)->vols[i]->v0C();
        }
    }
}

void SphereGroup::vf38(RVec3* lo, RVec3* hi) const {
    RVec3 c;
    RVec3 e;
    f32 r = this->f178;
    u8* o = ((u8*&)this->frame);
    e.x = r;
    e.y = r;
    e.z = r;
    c.x = ((RMtx*)o)->pos.x;
    c.y = ((RMtx*)o)->pos.y;
    c.z = ((RMtx*)o)->pos.z;
    MulAdd(&lo->x, &c.x, &e.x, -1.0f);
    MulAdd(&hi->x, &c.x, &e.x, 1.0f);
}

void AddSphereToGroup(u8* p, u8* s);

// Adds a sphere part (radius r) at c to the group.
void AddSpherePart(u8* grp, const RVec3* c, const void*, f32 r, f32 s0, f32 s1, f32, f32) {
    SphereShape* s = new ("SphereGroupPart") SphereShape(((CollShape*)grp)->owner, ((CollShape*)grp)->frame, s0, s1, r, *c);
    AddSphereToGroup(grp, (u8*)s);
}

void AddSphereToGroup(u8* p, u8* s) {
    SphGroupAll* g = (SphGroupAll*)p;
    g->vols[g->count] = (VSet*)s;
    f32* e = g->sph[g->count];
    e[0] = ((SphereShape*)s)->center.x;
    e[1] = ((SphereShape*)s)->center.y;
    e[2] = ((SphereShape*)s)->center.z;
    e[3] = ((SphereShape*)s)->radius;
    g->vols[g->count]->SetA(g->setA);
    f32 m = PSVECMag((const Vec*)((f32*)(s + 0x28)));
    f32 r = 0.5f + (m + ((SphereShape*)s)->radius);
    if (r > g->radius2) {
        g->radius2 = r;
        g->radius = r;
    }
    g->count++;
}

void fn_801A0444(u8* p, u8* q) {
    ((SphereGroup*)p)->child = q;
    ((SphereGroup*)p)->f164 = ((BoxShape*)q)->half.x;
    ((SphereGroup*)p)->f168 = ((BoxShape*)q)->half.y;
    ((SphereGroup*)p)->f16C = ((BoxShape*)q)->half.z;
}



// Squared distance between the frame centres of p and q.
static inline f32 CentreDist2(u8* p, u8* q) {
    RVec3 d;
    RMtx* fq = ((SphereGroup*)q)->frame;
    RMtx* fp = ((SphereGroup*)p)->frame;
    d.x = fp->pos.x - fq->pos.x;
    d.y = fp->pos.y - fq->pos.y;
    d.z = fp->pos.z - fq->pos.z;
    return PSVECDotProduct((const Vec*)&d, (const Vec*)&d);
}

// d = p's frame centre relative to box q's centre.
static inline void FromBoxCentre(RVec3* d, u8* p, u8* q) {
    RVec3 c;
    fn_801A1F44(&c, q);
    RMtx* fp = ((SphereGroup*)p)->frame;
    d->x = fp->pos.x - c.x;
    d->y = fp->pos.y - c.y;
    d->z = fp->pos.z - c.z;
}

// Collides sphere group p against volume q by q's type tag: groups (the heavier side drives), boxes (each member
// in box space, then the owning car's wheels clamped onto the box), spheres, tubes, rings, ragdolls, polygon
// volumes and polygon meshes (each member, then the car's wheels against the volume or mesh).

static inline f32 GroupBodyMass(const u8* body) { return ((const RigidBody*)body)->mass; }
static inline void HitGroup(u8* p, u8* q) {
    u8* pb;
    u8* qb = (u8*)((SphereGroup*)q)->owner;
    if (qb && (pb = ((u8*&)((SphereGroup*)p)->owner)) != 0 && GroupBodyMass(pb) < GroupBodyMass(qb)) {
        ((VGroup*)q)->v10(p);
        return;
    }
    f32 dd = CentreDist2(p, q);
    f32 r = ((SphereGroup*)p)->f178 + ((SphereGroup*)q)->f178;
    if (dd < r * r) {
        UpdateSphereGroup(q);
        for (int i = 0; i < ((SphereGroup*)q)->count; i++) {
            CollideSphereWithBox((u8*)((SphGroup*)q)->vols[i], ((SphereGroup*)p)->child, 0, 0);
        }
    }
}

void SphereGroup::vf10(u8* q) {
    u8* p = (u8*)this;
    RVec3* h;
    s32 type = ((CollShape*)q)->type;
    if (type == 'GRUP') {
        HitGroup(p, q);
    } else if (type == 'BOX ') {
        RVec3 d;
        FromBoxCentre(&d, p, q);
        f32 xDistance = __fabs(PSVECDotProduct((const Vec*)&d, (const Vec*)&((BoxShape*)q)->frame->rot.x));
        f32 xExtent = ((BoxShape*)q)->half.x;
        f32 xLimit = this->f178 + xExtent;
        if (!(xDistance < xLimit)) {
            return;
        }
        f32 zDistance = __fabs(PSVECDotProduct((const Vec*)&d, (const Vec*)&((BoxShape*)q)->frame->rot.z));
        f32 zExtent = ((BoxShape*)q)->half.z;
        f32 zLimit = this->f178 + zExtent;
        if (zDistance < zLimit) {
            u8* pb;
            RMtx* f = ((BoxShape*)q)->frame;
            pb = ((u8*&)this->owner);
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
            UpdateSphereGroup(p);
            for (int i = 0; i < this->count; i++) {
                CollideSphereWithBox((u8*)((SphGroup*)p)->vols[i], q, 0, &l);
            }
            u8* car;
            if (((BoxShape*)q)->surface < 8 && IsCarObj(car = ((u8*&)this->owner))) {
                int id = ((CarBody*)car)->index;
                for (int w = 0; w < 4; w++) {
                    PVec3A wp;
                    RVec3 bl;
                    RVec3 bw;
                    RVec3 n;
                    fn_801BEAEC(id, w, &wp);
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
                    MulVec(&bw, &bl, m);
                    bw.x = bw.x + m->pos.x;
                    bw.y = bw.y + m->pos.y;
                    bw.z = bw.z + m->pos.z;
                    n.x = wp.v[0] - bw.x;
                    n.y = wp.v[1] - bw.y;
                    n.z = wp.v[2] - bw.z;
                    f32 len = PSVECMag((const Vec*)&n.x);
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
        u8* pb = ((u8*&)this->owner);
        if (pb) {
            c.v[0] = c.v[0] + ((CollVolume*)pb)->offset.x;
            c.v[1] = c.v[1] + ((CollVolume*)pb)->offset.y;
            c.v[2] = c.v[2] + ((CollVolume*)pb)->offset.z;
        }
        if (((CollShape*)q)->type == 'SPHR') {
            CollideSphereWithBox(q, this->child, (RVec3*)&c, 0);
        } else {
            CollideFlatSphereBox(q, this->child, (RVec3*)&c, 0);
        }
    } else if (type == 'TUBE') {
        fn_8019EA7C(q, this->child);
    } else if (type == 'RING') {
        UpdateSphereGroup(p);
        for (int i = 0; i < this->count; i++) {
            CollideSphereRing((u8*)((SphGroup*)p)->vols[i], q);
        }
    } else if (type == 'RAGD') {
        ((VGroup*)q)->v10(p);
    } else if (type == 'POLY') {
        int id;
        u8* car;
        UpdateSphereGroup(p);
        for (int i = 0; i < this->count; i++) {
            ((VGroup*)q)->v10((u8*)((SphGroup*)p)->vols[i]);
        }
        car = ((u8*&)this->owner);
        if (IsCarObj(car)) {
            id = ((CarBody*)car)->index;
            for (int w = 0; w < 4; w++) {
                PVec3A wp;
                RVec3 n;
                RVec3 hit;
                RVec3 vel;
                f32 depth;
                fn_801BEAEC(id, w, &wp);
                SphScale(&vel.x, &((CarBody*)car)->mtx.rot.x.x, 0.3048f);
                if (CollideSpherePolyhedron(wp.v, (u32)q, &hit.x, &depth, &n.x, &vel.x, 1.0f)) {
                    BlendCarContact(id, w, &hit, (PVec3A*)&n);
                }
            }
        }
    } else if (type == 'PMSH') {
        u8* car;
        UpdateSphereGroup(p);
        for (int i = 0; i < this->count; i++) {
            ((VGroup*)q)->v10((u8*)((SphGroup*)p)->vols[i]);
        }
        car = ((u8*&)this->owner);
        if (IsCarObj(car)) {
            int id = ((CarBody*)car)->index;
            for (int w = 0; w < 4; w++) {
                RVec3 hits[64];
                PVec3A wp;
                PVec3A c;
                PVec3A d;
                int n;
                fn_801BEAEC(id, w, &wp);
                c = wp;
                SphAddScaled(c.v, c.v, &((CarBody*)car)->mtx.rot.y.x, 1.1f);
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
void SphereGroup::vf14(void) {
    RVec3 hits[64];
    PVec3A wp;
    PVec3A c;
    PVec3A d;
    int n;
    u8* car;
    UpdateSphereGroup(((u8*)this));
    for (int i = 0; i < this->count; i++) {
        ((SphGroup*)((u8*)this))->vols[i]->v14();
    }
    if (gTrackCollisionMesh) {
        car = ((u8*&)this->owner);
        if (IsCarObj(car)) {
            int id = ((CarBody*)car)->index;
            for (int w = 0; w < 4; w++) {
                fn_801BEAEC(id, w, &wp);
                c = wp;
                SphAddScaled(c.v, c.v, &((CarBody*)car)->mtx.rot.y.x, 1.0f);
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
int SphereGroup::vf18(const RVec3* from, const RVec3* dir, f32* t, RVec3* out) {
    const f32* c = &this->frame->pos.x;
    f32 d[3];
    d[0] = c[0] - ((const f32*)from)[0];
    d[1] = c[1] - ((const f32*)from)[1];
    d[2] = c[2] - ((const f32*)from)[2];
    f32 proj = PSVECDotProduct((const Vec*)d, (const Vec*)(((const f32*)dir)));
    f32 rad = this->f178;
    if (proj >= -rad && proj < *t + rad) {
        UpdateSphereGroup(((u8*)this));
        int hit = 0;
        for (int i = 0; i < this->count; i++) {
            u8* s = (u8*)((SphGroupDel*)((u8*)this))->vols[i];
            if (IntersectRaySphere((f32*)((const f32*)from), (f32*)((const f32*)dir), t, ((f32*)out), &((SphereShape*)s)->f34, ((SphereShape*)s)->radius)) {
                hit = 1;
            }
        }
        return hit;
    }
    return 0;
}

void SphereGroup::vf28(void) {
    for (int i = 0; i < this->count; i++) {
        ((SphGroup*)this)->vols[i]->v28();
    }
    this->f180 = -1;
}

void SphereGroup::vf44(u32 v) {
    this->x1C = v;
    ((VSet*)this->child)->SetB(v);
    for (int i = 0; i < this->count; i++) {
        ((SphGroupSet*)((u8*)this))->vols[i]->SetB(v);
    }
}

void CollShape::vf44(u32 v) {
    this->x1C = v; }

void SphereGroup::SetSurface(int v) {
    this->surface = v;
    ((VSet*)this->child)->SetA(((u32)v));
    for (int i = 0; i < this->count; i++) {
        ((SphGroupSet*)((u8*)this))->vols[i]->SetA(((u32)v));
    }
}

void SphereGroup::vf4C(void) {
    ((VEx*)this->child)->v4C();
    for (int i = 0; i < this->count; i++) {
        ((SphGroup*)((u8*)this))->vols[i]->v4C();
    }
}

// Sphere group layout (partial).
struct SphPart {
    f32 x, y, z;  // offset 0x0, local centre
    f32 r;        // offset 0xC
};

struct SphGroupData {
    u8 pad0[0x24];
    u8* vols[16];       // offset 0x24
    SphPart parts[16];  // offset 0x64
    f32 c[3];           // offset 0x164
    f32 rad;            // offset 0x170
    s32 count;          // offset 0x174
    f32 srad;           // offset 0x178
    u8* bound;          // offset 0x17C
};

// Scales the group and its members by s.
void ScaleSphereGroup(SphGroupData* g, f32 s) {
    g->srad = g->rad * s;
    for (int i = 0; i < g->count; i++) {
        SphPart* e = &g->parts[i];
        RVec3 t;
        t.x = e->x * s;
        t.y = e->y * s;
        t.z = e->z * s;
        ((SphereShape*)g->vols[i])->center = t;
        ((SphereShape*)g->vols[i])->radius = e->r * s;
    }
    f32 x = g->c[0] * s;
    f32 y = g->c[1] * s;
    f32 z = g->c[2] * s;
    u8* b = g->bound;
    ((BoxShape*)b)->half.x = x;
    ((BoxShape*)b)->half.y = y;
    ((BoxShape*)b)->half.z = z;
}

TubeBase::TubeBase(u32 a, u32 swap) : CollShape(a, swap) {
    if (swap) {
        SwapWordB((u8*)&this->rad);
        SwapWordB((u8*)&this->half);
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

int TubeBase::vf18(const RVec3* from, const RVec3* dir, f32* t, RVec3* n) {
    PVec3A hit;
    PVec3A on;
    f32 tr = 0.0f;
    f32 s = 0.0f;
    RMtx* m = this->frame;
    f32* axis = &m->rot.z.x;
    f32* org = &m->pos.x;
    if (ClosestApproachOfLines(((const f32*)from), ((const f32*)dir), org, axis, &tr, &s)) {
        s = ClampF(s, -this->half, this->half);
        if (tr > 0.0f && tr < *t) {
            MulAdd(hit.v, ((const f32*)from), ((const f32*)dir), tr);
            MulAdd(on.v, org, axis, s);
            f32 d2 = PSVECSquareDistance((const Vec*)hit.v, (const Vec*)on.v);
            f32 r = this->rad;
            if (d2 < r * r) {
                ((f32*)n)[0] = hit.v[0] - on.v[0];
                ((f32*)n)[1] = hit.v[1] - on.v[1];
                ((f32*)n)[2] = hit.v[2] - on.v[2];
                f32 len = PSVECMag((const Vec*)(((f32*)n)));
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
void TubeBase::vf4C(void) {
    TubeSeg s = *(TubeSeg*)&this->frame->rot.z;
    f32 a[3];
    f32 b[3];
    MulAdd(a, s.mid, s.dir, this->half);
    MulAdd(b, s.mid, s.dir, -this->half);
    DrawLineSegment(a, b, 0x40FFFF00, 2.0f * this->rad);
}

TubeShape::TubeShape(u32 a, u32 swap) : TubeBase(a, swap) {}

// Axis-aligned bounds of the volume: both axis end points (org +- axis * k), widened by k.
static inline void SetLowerXY(RVec3* out, const RVec3& a, f32 k, f32 y) {
    out->x = a.x - k;
    out->y = y;
}

void TubeShape::vf38(RVec3* lo, RVec3* hi) const {
    PVec3A org;
    PVec3A axis;
    RVec3 a;
    RVec3 b;
    RMtx* m = this->frame;
    f32 k = this->rad;
    org = *(PVec3A*)&m->pos;
    axis = *(PVec3A*)&m->rot.z;
    MulAdd(&a.x, org.v, axis.v, k);
    MulAdd(&b.x, org.v, axis.v, -k);
    {
        RVec3 mn;
        RVec3 la;
        RVec3 lb;
        lb.Set(b.x - k, b.y - k, b.z - k);
        const struct { f32 y; } bias = {a.y - k};
        SetLowerXY(&la, a, k, bias.y);
        const f32 laZ = a.z - k;
        la.z = laZ;
        mn.Set(la.x < lb.x ? la.x : lb.x, MinF(la.y, lb.y), MinF(la.z, lb.z));
        *lo = mn;
    }
    {
        RVec3 mx;
        RVec3 ha;
        RVec3 hb;
        hb.Set(b.x + k, b.y + k, b.z + k);
        ha.Set(a.x + k, a.y + k, a.z + k);
        mx.Set(ha.x > hb.x ? ha.x : hb.x, MaxF(ha.y, hb.y), MaxF(ha.z, hb.z));
        *hi = mx;
    }
}

void DebugPrint(const char* fmt, ...);

// Collides `p` against volume `o` by its type tag.
void TubeShape::vf10(u8* o) {
    u8* p = (u8*)this;
    switch (((CollShape*)o)->type) {
    case 'RAGD':
    case 'POLY':
    case 'RING':
        break;
    case 'FLSR':
        CollideTubeFlatSphere(p, o);
        break;
    case 'SPHR':
        fn_8019CE3C(o, (u32)p);
        break;
    case 'BOX ':
        fn_8019EA7C(p, o);
        break;
    case 'TUBE':
        CollideCapsuleCapsule(p, o);
        break;
    case 'GRUP':
        fn_8019EA7C(p, ((SphereGroup*)o)->child);
        break;
    default:
        DebugPrint("Unsupported collision type: Tube-%x", ((CollShape*)o)->type);
        break;
    }
}

// Collides the tube's two end caps as spheres.
void TubeShape::vf14(void) {
    u8* p = (u8*)this;
    PVec3A a;
    PVec3A b;
    PVec3A zero;
    PVec3A dir = *(PVec3A*)(PTR(p, 0xC) + 0x18);
    PVec3A mid = *(PVec3A*)(PTR(p, 0xC) + 0x24);
    f32 h = F32(p, 0x28);
    MulAdd(a.v, mid.v, dir.v, h);
    MulAdd(b.v, mid.v, dir.v, -h);
    f32 r = F32(p, 0x24);
    zero.v[0] = 0.0f;
    zero.v[1] = 0.0f;
    zero.v[2] = 0.0f;
    ResolveSphereGroundCollision(p, (f32*)&a, (f32*)&zero, r);
    ResolveSphereGroundCollision(p, (f32*)&b, (f32*)&zero, r);
}

void TubeShape::vf4C(void) {
    if (this->surface < 1000) {
        f32 x = this->rad;
        f32 z = this->half;
        ScaleAndDrawDebugFrame(((u8*&)this->frame), x, x, z, 0x40FFFF00);
    } else {
        f32 x = this->rad;
        f32 z = this->half;
        ScaleAndDrawDebugFrame(((u8*&)this->frame), x, x, z, 0x4000FF80);
    }
}

BoxShape::BoxShape(u32 a, u32 swap) : CollShape(a, swap) {
    if (swap) {
        SwapWordB((u8*)&this->half);
        SwapWordB((u8*)&this->half.y);
        SwapWordB((u8*)&this->half.z);
        SwapWordB((u8*)&this->radius);
        SwapWordB((u8*)&this->a34);
    }
}

void BoxShape::vf10(u8* obj) {
    u8* a = (u8*)this;
    switch (((CollShape*)obj)->type) {
    case 'FLSR':
        CollideFlatSphereBox(obj, a, 0, 0);
        break;
    case 'SPHR':
        CollideSphereWithBox(obj, a, 0, 0);
        break;
    case 'TUBE':
        fn_8019EA7C(obj, a);
        break;
    case 'GRUP':
        ((VGroup*)obj)->v10(a);
        break;
    }
}

int BoxShape::vf18(const RVec3* a, const RVec3* b, f32* c, RVec3* out) {
    u8* p = (u8*)this;
    f32 z = this->half.z;
    f32 y = this->half.y;
    f32 x = this->half.x;
    if (IntersectRayBox((RVec3*)((u8*)a), (RVec3*)((u8*)b), (f32*)((u8*)c), (RMtx*)((VEx*)p)->v50(), x, y, z)) {
        out->x = 0.0f;
        out->y = 1.0f;
        out->z = 0.0f;
        return 1;
    }
    return 0;
}

void fn_801A1F44(RVec3* out, u8* q) {
    RMtx* o = (RMtx*)VE(q)->v50();
    *(PVec3A*)out = *(PVec3A*)&o->pos;
}

// Axis-aligned bounds of the box: its 8 corners (+-hx, +-hy, +-hz) through the volume's frame.
static inline void BoxCorners(RVec3* c, f32 hx, f32 hy, f32 hz) {
    f32 nz;
    f32 ny;
    f32 nx;
    ny = -hy;
    nx = -hx;
    nz = -hz;
    c[0].y = hy; c[0].x = hx; c[0].z = hz;
    c[1].x = nx; c[1].y = hy; c[1].z = hz;
    c[2].x = hx; c[2].y = ny; c[2].z = hz;
    c[3].x = nx; c[3].y = ny; c[3].z = hz;
    c[4].x = hx; c[4].y = hy; c[4].z = nz;
    c[5].x = nx; c[5].y = hy; c[5].z = nz;
    c[6].x = hx; c[6].y = ny; c[6].z = nz;
    c[7].x = nx; c[7].y = ny; c[7].z = nz;
}

void BoxShape::vf38(RVec3* lo, RVec3* hi) const {
    RVec3 c[8];
    BoxCorners(c, this->half.x, this->half.y, this->half.z);
    RVec3 w;
    *lo = ((RMtx*)VE(((const u8*)this))->v50())->pos;
    *hi = ((RMtx*)VE(((const u8*)this))->v50())->pos;
    for (int i = 0; i < 8; i++) {
        RMtx* m = (RMtx*)VE(((const u8*)this))->v50();
        MulVec(&w, &c[i], m);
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

void BoxShape::vf4C(void) {
    u8* p = (u8*)this;
    PlainValMatrix* src = (PlainValMatrix*)((VEx*)p)->v50();
    PlainValMatrix x;
    x = *src;
    const RVec3* c = (const RVec3*)&this->half;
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
void OrientedBoxShape::vf0C(void) {
    RMtx* f = this->frame;
    ((PVec3A*)&this->rot)[0] = ((PVec3A*)&f->rot)[0];
    ((PVec3A*)&this->rot)[1] = ((PVec3A*)&f->rot)[1];
    ((PVec3A*)&this->rot)[2] = ((PVec3A*)&f->rot)[2];
    MulVec((RVec3*)&this->world, (RVec3*)&this->centre, f);
    this->world.x = this->world.x + f->pos.x;
    this->world.y = this->world.y + f->pos.y;
    this->world.z = this->world.z + f->pos.z;
}

RagdollShape::RagdollShape(const RMtx* frame, void* strip, CollVolume* owner, f32 r) : CollShape(frame, owner, 'RAGD', 1.0f, 1.0f) {
    u8* p = (u8*)this;
    ((void*&)this->f30) = strip;
    SetRagdollShapeParams(p, r, 0, -1);
}

void SetRagdollShapeParams(u8* p, f32 r, u32 a, u32 b) {
    ((RagdollShape*)p)->radius = r;
    ((RagdollShape*)p)->f28 = a;
    ((RagdollShape*)p)->f2C = b;
}

void RagdollShape::vf38(RVec3* lo, RVec3* hi) const {
    f32 r = this->radius;
    RMtx* o = this->frame;
    RVec3 e;
    e.x = 1.0f;
    e.y = 1.0f;
    e.z = 1.0f;
    MulAdd(&lo->x, &o->pos.x, &e.x, -r);
    MulAdd(&hi->x, &o->pos.x, &e.x, r);
}

void GetPSysParticles(s32 sys, s32* n, RVec3** pts, s32* stride);
void fn_801C28A8(s32 sys, const PlainValMatrix* f, const RVec3* ext, const RVec3* vel, const RVec3* spin, s32 a, s32 b,
                 RVec3* at, RVec3* push);

static inline f32 DistSq(const RVec3* a, const RVec3* b) {
    RVec3 d;
    d.x = a->x - b->x;
    d.y = a->y - b->y;
    d.z = a->z - b->z;
    return PSVECDotProduct((const Vec*)&d, (const Vec*)&d);
}

// Moves frame x by c, given in its own axes.
static inline void Shift(PlainValMatrix* x, const RVec3* c) {
    RVec3 w;
    MulVec(&w, c, (RMtx*)x);
    x->origin.x += w.x;
    x->origin.y += w.y;
    x->origin.z += w.z;
}

// Particle sphere against an object: a group collides its box-shaped body (moving with the car, if any), a
// box itself; the particle system resolves the contact and a hard push plays the hit sound.
struct RVec3C : RVec3 {
    RVec3C(f32 a, f32 b, f32 c) {
        x = a;
        y = b;
        z = c;
    }
};

static inline f32 BoxRad(u8* o) { return ((BoxShape*)o)->radius; }


void RagdollShape::vf10(u8* o) {
    // Reads the box half extents z first. The helper and its name are reconstructed from the load order.
    struct HalfExtents {
        static RVec3C Read(u8* shape) {
            f32 x;
            f32 y;
            f32 z;
            z = ((BoxShape*)shape)->half.z;
            y = ((BoxShape*)shape)->half.y;
            x = ((BoxShape*)shape)->half.x;
            return RVec3C(x, y, z);
        }
    };
    if (((CollShape*)o)->type == 'GRUP') {
        f32 dd = DistSq(&this->frame->pos, &((CollShape*)o)->frame->pos);
        f32 r = this->radius + VE(o)->v3C();
        if (dd < r * r) {
            u8* box = ((SphereGroup*)o)->child;
            RVec3 c = *(RVec3*)&((OrientedBoxShape*)box)->centre;
            RVec3 vel;
            vel.x = 0.0f;
            vel.y = 0.0f;
            vel.z = 0.0f;
            RVec3 spin;
            spin.x = 0.0f;
            spin.y = 0.0f;
            spin.z = 0.0f;
            PlainValMatrix x;
            u8* body = ((u8*&)((CollShape*)o)->owner);
            if (body) {
                vel = ((RigidBody*)body)->vel;
                spin = ((RigidBody*)body)->avel;
                c.x += ((RigidBody*)body)->offset.x;
                c.y += ((RigidBody*)body)->offset.y;
                c.z += ((RigidBody*)body)->offset.z;
            }
            x = *(PlainValMatrix*)VE(box)->v54();
            Shift(&x, &c);
            RVec3 at;
            RVec3 push;
            fn_801C28A8(this->f30, &x, &(const RVec3C&)HalfExtents::Read(box), &vel, &spin, this->f28, this->f2C, &at, &push);
            if (PSVECDotProduct((const Vec*)&push, (const Vec*)&push) > 10.0f) {
                ProcessCollisionResponse(o, 0, &at, &push, &((const RVec3C&)RVec3C(0.0f, 1.0f, 0.0f)).x, this->surface);
            }
        }
    } else if (((CollShape*)o)->type == 'BOX ') {
        f32 dd = DistSq(&this->frame->pos, &((RMtx*)VE(o)->v50())->pos);
        f32 r = this->radius + BoxRad(o);
        if (dd < r * r) {
            RVec3 vel;
            vel.x = 0.0f;
            vel.y = 0.0f;
            vel.z = 0.0f;
            RVec3 spin;
            spin.x = 0.0f;
            spin.y = 0.0f;
            spin.z = 0.0f;
            u8* body = ((u8*&)((CollShape*)o)->owner);
            if (body) {
                vel = ((RigidBody*)body)->vel;
                spin = ((RigidBody*)body)->avel;
            }
            fn_801C28A8(this->f30, (PlainValMatrix*)VE(o)->v50(), &(const RVec3C&)HalfExtents::Read(o), &vel, &spin, 0, -1, 0, 0);
        }
    } else if (((CollShape*)o)->type == 'POLY') {
        s32 n = 0;
        RVec3* pts;
        s32 stride;
        GetPSysParticles(this->f30, &n, &pts, &stride);
        for (int i = 0; i < n; i++) {
            RVec3 hit;
            f32 depth;
            RVec3 dir;
            if (CollideSpherePolyhedron(&pts[i].x, (u32)o, &hit.x, &depth, &dir.x, &((const RVec3C&)RVec3C(0.0f, 0.0f, 0.0f)).x, 0.25f)) {
                MulAdd(&pts[i].x, &pts[i].x, &dir.x, depth);
            }
        }
    }
}

u8* OrientedBoxShape::vf54(void) {
    return (u8*)&this->rot; }

f32 SphereGroup::Radius(void) {
    return this->f178; }

void RagdollShape::vf4C(void) {
    DrawDebugSphere((u8*)&this->frame->pos, this->radius, lbl_8055E598.value); }

RingVol::RingVol(u32 a, u32 swap) : CollShape(a, swap) {
    if (swap) {
        SwapWordB((u8*)&this->inner);
        SwapWordB((u8*)&this->ring);
    }
}


// Collides ring `p` against volume `o` by its type tag.
void RingVol::vf10(u8* o) {
    switch (((CollShape*)o)->type) {
    case 'POLY':
        break;
    case 'SPHR':
        CollideSphereRing(o, ((u8*)this));
        break;
    case 'GRUP':
        for (int i = 0; i < ((SphereGroup*)o)->count; i++) {
            CollideSphereRing((u8*)((SphGroupDel*)o)->vols[i], ((u8*)this));
        }
        break;
    case 'BOX ':
        if (!lbl_8055E5A4) {
            lbl_8055E5A4 = 1;
            DebugPrint("%s", "Unsupported collision type: Ring-box");
        }
        break;
    case 'RAGD':
        if (!lbl_8055E5A5) {
            lbl_8055E5A5 = 1;
            DebugPrint("%s", "Unsupported collision type: Ring-Ragdoll");
        }
        break;
    case 'FLSR':
        CollideFlatSphereRing(o, ((u8*)this));
        break;
    default:
        fn_802E317C("Unsupported collision type: Ring-%x", ((CollShape*)o)->type);
        break;
    }
}

void RingVol::vf14(void) {}

// Axis-aligned bounds: the 8 corners of the local box (+-(r + h), +-(r + h), +-h) through the frame.
void RingVol::vf38(RVec3* lo, RVec3* hi) const {
    f32 h = this->ring;
    f32 a = this->inner + h;
    RVec3 c[8] = {
        RVec3(-a, -a, -h), RVec3(-a, -a, h), RVec3(-a, a, -h), RVec3(-a, a, h),
        RVec3(a, -a, -h),  RVec3(a, -a, h),  RVec3(a, a, -h),  RVec3(a, a, h),
    };
    RVec3 w;
    *lo = this->frame->pos;
    *hi = this->frame->pos;
    for (int i = 0; i < 8; i++) {
        RMtx* m = this->frame;
        MulVec(&w, &c[i], m);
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

void RingVol::vf4C(void) {
    DrawDebugSphere((u8*)&this->frame->pos, this->inner + this->ring, lbl_8055E598.value); }

PolyShape::PolyShape(const RMtx* a, const PolyPlane* planes, s32 n, const RVec3* lo, const RVec3* hi, f32 f1, f32 f2) : CollShape(a, (CollVolume*)0, 'POLY', f1, f2) {
    u8* p = (u8*)this;
    ((u32&)this->fDC) = 0;
    this->n = n;
    for (int i = 0; i < this->n; i++) {
        this->planes[i].n = planes[i].n;
        this->planes[i].d = planes[i].d;
    }
    this->lo.x = lo->x;
    this->lo.y = lo->y;
    this->lo.z = lo->z;
    this->hi.x = hi->x;
    this->hi.y = hi->y;
    this->hi.z = hi->z;
}

ValueTable* LoadValueTable(const char* name);  // open a .val table
void FreeValueTable(ValueTable* table);        // release it

// Polyhedron volume ('POLY') from the named table: extents, then its "plane" (n, k) and
// "curve" (center, axis, radius) entries.
PolyShape::PolyShape(const RMtx* id, const char* name, f32 s0, f32 s1) : CollShape(id, 0, 'POLY', s0, s1) {
    u8* p = (u8*)this;
    PolyPlane* pl;
    ValueNode* n;
    ValueTable* t;
    ValueNode* ext;
    int i;
    t = LoadValueTable(name);
    ((PolyShape*)p)->n = 0;
    ((PolyShape*)p)->fDC = 0;
    ext = t->FindChild("extents");
    *(ValVec3*)&((PolyShape*)p)->lo = ext->GetVec3("min");
    *(ValVec3*)&((PolyShape*)p)->hi = ext->GetVec3("max");
    for (i = 0; (n = (ValueNode*)t->GetChild(i)) != 0; i++) {
        if (strcmp(n->GetName(), "plane") == 0) {
            pl = &this->planes[this->n++];
            *(ValVec3*)&pl->n = n->GetVec3("n");
            pl->d = n->GetFloat("k");
        } else if (strcmp(n->GetName(), "curve") == 0) {
            PolyCurve* c;
            c = &this->curves[this->fDC++];
            *(ValVec3*)&c->center = n->GetVec3("center");
            *(ValVec3*)&c->axis = n->GetVec3("axis");
            c->radius = n->GetFloat("radius");
        }
    }
    FreeValueTable(t);
}

// Axis-aligned bounds of the extents (0x24 min, 0x30 max) through the frame, padded by 1.5 in x and z.
// Helper name/boundary unproven: translate one complete rotated point.
static inline void TranslatePolyPointInputs(RVec3* out, const RMtx* frame, f32 x, f32 y, f32 z) {
    out->x = x + frame->pos.x;
    out->y = y + frame->pos.y;
    out->z = z + frame->pos.z;
}

void PolyShape::vf38(RVec3* lo, RVec3* hi) const {
    RVec3 b;
    RVec3 a;
    RMtx* f = this->frame;
    MulVec(&a, (RVec3*)&this->lo, f);
    a.x = a.x + f->pos.x;
    a.y = a.y + f->pos.y;
    a.z = a.z + f->pos.z;
    RMtx* g = this->frame;
    MulVec(&b, (RVec3*)&this->hi, g);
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
    f32 a = PSVECDotProduct((const Vec*)((u8*)&this->hi), (const Vec*)((u8*)&this->hi));
    f32 b = PSVECDotProduct((const Vec*)((u8*)&this->lo), (const Vec*)((u8*)&this->lo));
    return (f32)sqrt(b > a ? b : a);
}

// Sphere (and flat sphere 'FLSR') against the world: each point attached to the owner body
// (lifted 0.25), then the sphere itself; contacts go to DispatchSphereContact.
// The owner body as seen here: its frame at 0x3C and its attached points.
struct OwnerBody {
    u8 pad0[0x3C];
    RMtx frame;  // offset 0x3C
};

void PolyShape::vf10(u8* p) {
    RVec3 pt;
    PVec3A n1;
    PVec3A hit1;
    PVec3A n2;
    PVec3A hit2;
    PVec3A vel1;
    PVec3A vel2;
    PVec3A down;
    f32 depth1;
    f32 depth2;
    switch (((FlatSphereShape*)p)->type) {
    case 'FLSR': {
        down.v[0] = 0.0f;
        down.v[1] = -1.0f;
        down.v[2] = 0.0f;
        f32 k = (f32)__fabs(PSVECDotProduct((const Vec*)down.v, (const Vec*)&((FlatSphereShape*)p)->frame->rot.y));
        ((FlatSphereShape*)p)->radius = ((FlatSphereShape*)p)->across + k * (((FlatSphereShape*)p)->along - ((FlatSphereShape*)p)->across);
    }
    case 'SPHR':
        break;
    default:
        return;
    }
    {
        OwnerBody* owner = (OwnerBody*)((FlatSphereShape*)p)->owner;
        if (owner) {
            Corner* e = ((RigidBody*)owner)->contacts;
            if (e) {
                for (; e; e = e->next) {
                    RVec3* lp = &e->pos;
                    MulVec(&pt, lp, &owner->frame);
                    pt.x = pt.x + owner->frame.pos.x;
                    pt.y = pt.y + owner->frame.pos.y;
                    pt.z = pt.z + owner->frame.pos.z;
                    pt.y += 0.25f;
                    vel1.v[0] = 0.0f;
                    vel1.v[1] = 0.0f;
                    vel1.v[2] = 0.0f;
                    if (CollideSpherePolyhedron(&pt.x, ((u32)this), hit1.v, &depth1, n1.v, vel1.v, 0.25f)) {
                        DispatchSphereContact(p, (u8*)((u32)this), (const RVec3*)hit1.v, (RVec3*)n1.v, 0, 0, depth1, 0.0f, 0.0f);
                    }
                }
            }
        }
        vel2.v[0] = 0.0f;
        vel2.v[1] = 0.0f;
        vel2.v[2] = 0.0f;
        if (CollideSpherePolyhedron(&((SphereShape*)p)->f34, ((u32)this), hit2.v, &depth2, n2.v, vel2.v, ((SphereShape*)p)->radius)) {
            DispatchSphereContact(p, (u8*)((u32)this), (const RVec3*)hit2.v, (RVec3*)n2.v, 0, 0, depth2, 0.0f, 0.0f);
        }
    }
}


// Debug draw: a line from the frame origin along each of the volume's rays (direction * length, frame space).
void PolyShape::vf4C(void) {
    u8* p = (u8*)this;
    PVec3A o;
    RVec3 v;
    RVec3 w;
    const f32* d = (const f32*)this->planes;
    u32 color = lbl_8055E598.value;
    o = *(PVec3A*)&this->frame->pos;
    for (int i = 0; i < this->n; d += 4, i++) {
        f32 len = d[3];
        v.x = d[0] * len;
        v.y = d[1] * len;
        v.z = d[2] * len;
        RMtx* f = this->frame;
        MulVec(&w, &v, f);
        w.x = w.x + f->pos.x;
        w.y = w.y + f->pos.y;
        w.z = w.z + f->pos.z;
        DrawLineSegment(o.v, &w.x, color, 0.3f);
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
    u8* p = (u8*)this;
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
    u8* p = (u8*)this;
    if (b) {
        this->mesh = (u8*)(this + 1);
        SwapPMesh((u8*)(this + 1));
    }
}

MeshShape::~MeshShape(void) {
    fn_801CFF14(this->mesh);
}

void MeshShape::vf10(u8* o) {
    if (((CollShape*)o)->type == 'GRUP') {
        ((VGroup*)o)->v10(((u8*)this));
    } else if (((CollShape*)o)->type == 'SPHR') {
        PlainRVec3 hits[64];  // plain storage: an array of the constructor type changes the registers
        int n = 64;
        u8* sph = o;
        f32 r = ((SphereShape*)sph)->radius;
        FindSphereMeshContacts(this->mesh, (RVec3*)&((SphereShape*)sph)->f34, (RVec3*)hits, &n, (u32)this->frame, 2.0f * r);
        for (int i = 0; i < n; i++) {
            fn_8019AA18(sph, (u32)&hits[i], 0x6E, (u32)((u8*)this));
        }
    }
}

// Ray from + t*dir against the mesh volume, tested in the volume's frame; the hit normal is turned
// back into world space.
int MeshShape::vf18(const RVec3* from, const RVec3* dir, f32* t, RVec3* n) {
    RVec3 lf;
    RVec3 ld;
    RVec3 ln;
    RMtx* f = this->frame;
    lf.x = from->x - f->pos.x;
    lf.y = from->y - f->pos.y;
    lf.z = from->z - f->pos.z;
    {
        f32 x = Dot3(lf.x, f->rot.x.x, lf.y, f->rot.x.y, lf.z, f->rot.x.z);
        f32 y = Dot3(lf.x, f->rot.y.x, lf.y, f->rot.y.y, lf.z, f->rot.y.z);
        f32 z = Dot3(lf.x, f->rot.z.x, lf.y, f->rot.z.y, lf.z, f->rot.z.z);
        lf.x = x;
        lf.y = y;
        lf.z = z;
    }
    MulVecT(&ld, dir, this->frame);
    if (RaycastPMesh(this->mesh, &lf, &ld, t, &ln)) {
        MulVec(n, &ln, this->frame);
        return 1;
    }
    return 0;
}

void MeshShape::vf38(RVec3* a, RVec3* b) const {
    *a = this->min;
    *b = this->max;
}

f32 MeshShape::Radius(void) {
    u8* p = (u8*)this;
    f32 a = PSVECDotProduct((const Vec*)&this->max, (const Vec*)&this->max);
    f32 b = PSVECDotProduct((const Vec*)&this->min, (const Vec*)&this->min);
    return (f32)sqrt(b > a ? b : a);
}

void MeshShape::vf4C(void) {
    DrawPMeshWireframe(this->mesh, (u32)this->frame); }

void fn_801A44D4(SolGroup* g) {
    for (int i = 0; i < g->count; i++) {
        fn_801A49FC((u8*)g->items[i]);
    }
}

void fn_801A4538(void* a) { fn_8012C4E4(a, (void*)fn_801A44D4, 0); }

void* ResourceGet(const char* name, u32 type, u32* info, s32* size, bool* first, bool* swapped);  // res.cpp
void fn_801A4768(s32* p, s32 base);
void fn_801A4780(s32* p, s32 base);
void fn_801A4798(s32* p, s32 base);
void fn_801A47B0(s32* p, s32 base);

/* Helper name unproven */
static inline void SwapStaticObjectHeader(u8* l) {
    u8* objs = l + 0x4;
    SwapWordB(l + 0x0);
    SwapWordB(l + 0x8);
    SwapWordB(objs);
    SwapWordB(l + 0xC);
    SwapWordB(l + 0x10);
    fn_801A4768((s32*)objs, (s32)l);
    fn_801A4780((s32*)(l + 0x10), (s32)l);
    fn_801A4798((s32*)(l + 0xC), (s32)l);
}

// Loads the static-object list resource ('SOBL'): on first load byte-swaps it, turns its offsets into
// pointers and sets up each object.
u8* LoadSolFile(const char* name) {
    u32 info;
    bool swapped = 0;
    u8* l = (u8*)ResourceGet(name, 'SOBL', &info, 0, 0, &swapped);
    if (l && swapped) {
        SwapStaticObjectHeader(l);
        int i;
        for (i = 0; i < ((SolGroup*)l)->count; i++) {
            SwapWordB((u8*)&((SolGroup*)l)->items[i]);
            fn_801A47B0((s32*)&((SolGroup*)l)->items[i], (s32)l);
        }
        for (i = 0; i < (s32)((SolGroup*)l)->unk8; i++) {
            SwapHalfB((u8*)&((SolGroup*)l)->index[i]);
        }
        SwapQuadtreeNodeBytes((u8*)((SolGroup*)l)->nodes, 0);
        for (i = 0; i < ((SolGroup*)l)->count; i++) {
            u8* o = (u8*)((SolGroup*)l)->items[i];
            bool sw = swapped;
            u8* vol = o + 0x4C;
            new (o) StaticCollObject(sw, vol);
        }
        ((SolGroup*)l)->release = (void (*)(SolGroup*))fn_801A4538;
    }
    return l;
}

void fn_801A4768(s32* p, s32 base) {
    if (*p) {
        *p += base;
    }
}

void fn_801A4780(s32* p, s32 base) {
    if (*p) {
        *p += base;
    }
}

void fn_801A4798(s32* p, s32 base) {
    if (*p) {
        *p += base;
    }
}

void fn_801A47B0(s32* p, s32 base) {
    if (*p) {
        *p += base;
    }
}

void EnableAllStaticColl(SolGroup* g) {
    for (int i = 0; i < g->count; i++) {
        g->items[i]->b40 = 1;
    }
}

void fn_801A47FC(SolGroup* g) {
    if (g) {
        for (int i = 0; i < g->count; i++) {
            fn_801A49E8((u8*)g->items[i]);
        }
    }
}

struct OnMsg {
    u32 id;
    u8 on;
};

void SetStaticCollEnabled(u8* p, u32 v) {
    if (((StaticCollObject*)p)->b40 != v) {
        OnMsg m;
        m.id = ((StaticCollObject*)p)->f38;
        m.on = v;
        fn_801796EC(0xC, &m, 8);
        ((StaticCollObject*)p)->b40 = v;
    }
}

void StaticCollObject::vf0C(void) {
    VE(this->vol)->v18("dyno", "unknown"); }

void GetGroundHeightAt(f32 x, f32 z, f32* y, int a);

// Refreshes the attached volume and drops it (and the anchor) onto the ground.
void DropAttachedVolumeToGround(u8* p) {
    ((StaticCollObject*)p)->b40 = 1;
    ((VMesh*)((StaticCollObject*)p)->shape)->v0C();
    u8* o = (u8*)((StaticCollObject*)p)->shape;
    s32 type = ((CollShape*)o)->type;
    if (type == 'SPHR') {
        GetGroundHeightAt(((SphereShape*)o)->f34, ((SphereShape*)o)->f3C, &((SphereShape*)o)->f38, 0);
        GetGroundHeightAt(((StaticCollObject*)p)->pose.pos.x, ((StaticCollObject*)p)->pose.pos.z, &((StaticCollObject*)p)->pose.pos.y, 0);
    }
    if (type == 'TUBE') {
        f32 dir = F32(p, 0x20) > 0.0f ? -1.0f : 1.0f;
        f32 len = ((TubeShape*)((StaticCollObject*)p)->shape)->half;
        f32 r = dir * len;
        f32 end[3];
        end[0] = F32(p, 0x28) + F32(p, 0x1C) * r;
        end[1] = F32(p, 0x2C) + F32(p, 0x20) * r;
        end[2] = F32(p, 0x30) + F32(p, 0x24) * r;
        GetGroundHeightAt(end[0], end[2], (f32*)(p + 0x2C), 0);
    }
}

void fn_801A49E8(u8* p) {
    if (((StaticCollObject*)p)->vol) {
        fn_801D0650(p);
    }
}

void fn_801A49FC(u8* p) {
    if (((StaticCollObject*)p)->vol) {
        fn_801D06C4(p);
    }
}

void fn_801A4A10(u8* p, const RVec3* c, void* f, const RVec3* b) {
    if (((StaticCollObject*)p)->b40) {
        HandleCarHitSObj(p, c, f);
        if (((StaticCollObject*)p)->vol) {
            ProcessCarEvent(p, c, f, b);
        }
    }
}

StaticCollObject::StaticCollObject(u32 a, u32 b, CollShape* s, const PlainValMatrix* f, ValueNode* c) {
    u8* p = (u8*)this;
    f38 = a;
    ((u32&)vol) = (u32)c;
    f34 = b;
    shape = s;
    *(Pose12s*)&this->pose = *(const Pose12s*)f;
    ((VMesh*)s)->v2C(p);
    DropAttachedVolumeToGround(p);
}

// Static object from file data (byte-swapped when `swap`); its collision volume is built in place at
// vol according to the volume's tag.
StaticCollObject::StaticCollObject(bool swap, u8* vol) {
    u8* o = (u8*)this;
    if (swap) {
        SwapWordB((u8*)&this->f34);
        SwapWordB((u8*)&this->f38);
        f32* w = &this->pose.rot.x.x;
        for (int i = 0; i < 12; i++) {
            SwapWordB((u8*)&w[i]);
        }
    }
    this->vol = 0;
    s32 tag = ((CollShape*)vol)->type;
    if (swap) {
        SwapWordB((u8*)&tag);
    }
    switch (tag) {
    case 'BOX ':
        this->shape = new (vol) BoxShape((u32)o, swap);
        break;
    case 'SPHR':
        this->shape = new (vol) SphereShape((u32)o, swap);
        break;
    case 'TUBE':
        this->shape = new (vol) TubeShape((u32)o, swap);
        break;
    case 'RING':
        this->shape = new (vol) RingVol((u32)o, swap);
        break;
    case 'PMSH':
        this->shape = new (vol) MeshShape((u32)o, swap);
        break;
    default:
        this->shape = 0;
        break;
    }
    DropAttachedVolumeToGround(o);
}

void LoadTrackMesh(void) { gTrackCollisionMesh = LoadPMesh("track.msh"); }

void UnloadTrackMesh(void) {
    if (gTrackCollisionMesh) {
        fn_801CFF14(gTrackCollisionMesh);
        gTrackCollisionMesh = 0;
    }
}

int RaycastTrackMesh(const RVec3* a, const RVec3* b, f32* c, RVec3* d, s32* out) {
    if (gTrackCollisionMesh && RaycastPMesh(gTrackCollisionMesh, a, b, c, d)) {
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
    this->f180 = -1; }

f32 BoxShape::Radius(void) {
    return this->radius; }

f32 RagdollShape::Radius(void) {
    return this->radius; }

f32 RingVol::Radius(void) {
    return this->ring; }

int CollShape::vf18(const RVec3*, const RVec3*, f32*, RVec3*) { return 0; }

// Provisional original ownership: out-of-line destructors in retail function order.
StaticCollObject::~StaticCollObject(void) {}

u32 StaticCollObject::vf08(void) {
    return ((u32&)this->vol); }

u8* StaticCollObject::vf10(void) {
    return (u8*)&this->pose.pos; }

u8 StaticCollObject::vf14(void) {
    return this->b40; }

void StaticCollObject::vf18(u32 v) {
    u8* p = (u8*)this; SetStaticCollEnabled(p, v); }

void StaticCollObject::vf1C(int surface) {
    u8* o = ((u8*&)this->shape);
    if (o) {
        VE(o)->v40(surface);
    }
}

s32 StaticCollObject::vf20(void) {
    u8* o = ((u8*&)this->shape);
    if (o) {
        return ((CollShape*)o)->surface;
    }
    return -1;
}

u32 StaticCollObject::vf24(void) {
    return this->f34; }

void StaticCollObject::vf28(u32 v) {
    this->f34 = v; }

u8 lbl_8055A518 = 1;  // unused in ET (its users are gone); last object of .sdata



}  // extern "C"

