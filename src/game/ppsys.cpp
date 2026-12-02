// Point-particle systems (0x801C109C-0x801C2F58): "ppsys", the Verlet cloth/strip solver behind the loose
// panels (panelvol). Particles (position, previous position, acceleration, two per-particle weights and a
// free flag) are joined by distance sticks and pinned to moving frames by anchors; a step integrates,
// relaxes the constraints and resets the accelerations to gravity. Names are guesses apart from the strings.
#include "game/common.h"
#include <revolution/MTX/vec.h>
#include "game/rvec.h"
#include "game/vpos.h"

// The vector with retail's out-of-line empty default constructor (game/vec3_init.h's Vec3Storage), declared here on
// the particle system's RVec3.
struct Vec3Storage : RVec3 {
    Vec3Storage(void);
};
#include "game/rmtx.h"
#include "game/mathutil.h"
#include "game/tadds.h"
#include "game/tscale.h"

// A distance constraint between two particles.
struct PStick {
    s32 a;      // offset 0x0
    s32 b;      // offset 0x4
    f32 rest;   // offset 0x8
    u8 slack;   // offset 0xC: may shorten (rope) rather than stay rigid
    f32 stiff;  // offset 0x10
};

// A particle pinned to a point in a moving frame.
struct PAnchor {
    s32 idx;          // offset 0x0
    const RMtx* mtx;  // offset 0x4
    RVec3 local;      // offset 0x8
    u8 on;            // offset 0x14
};

struct PLink {
    s32 a;      // offset 0x0
    s32 b;      // offset 0x4
    f32 c;      // offset 0x8
    f32 d;      // offset 0xC
    f32 e;      // offset 0x10
    f32 f;      // offset 0x14
    const void* g;    // offset 0x18
};

// Setup records.
struct PVertDesc {
    RVec3 pos;  // offset 0x0
    f32 w34;    // offset 0xC
    f32 w30;    // offset 0x10
};

struct PEdgeDesc {
    s32 a;      // offset 0x0
    s32 b;      // offset 0x4
    f32 extra;  // offset 0x8
    f32 stiff;  // offset 0xC: negative = slack
};

struct PPinDesc {
    s32 idx;           // offset 0x0
    const RMtx* mtx;   // offset 0x4
    const RVec3* at;   // offset 0x8: world point, or 0 = the particle's position
};

struct PSysDesc {
    PVertDesc* verts;   // offset 0x0
    PEdgeDesc* edges;   // offset 0x4
    PPinDesc* pins;     // offset 0x8
    PLink* links;       // offset 0xC
    s32 nVerts;         // offset 0x10
    s32 nEdges;         // offset 0x14
    s32 nPins;          // offset 0x18
    s32 nLinks;         // offset 0x1C
};

class PSys {
public:
    PSys(int nPart, int nStick, int nAnchor, int nLink);
    ~PSys(void);
    u8* mem;            // offset 0x0
    s32 maxPart;        // offset 0x4
    s32 maxStick;       // offset 0x8
    s32 maxAnchor;      // offset 0xC
    s32 maxLink;        // offset 0x10
    s32 nPart;          // offset 0x14
    s32 nStick;         // offset 0x18
    s32 nAnchor;        // offset 0x1C
    s32 nLink;          // offset 0x20
    RVec3* pos;         // offset 0x24
    RVec3* old;         // offset 0x28
    RVec3* acc;         // offset 0x2C
    f32* w30;           // offset 0x30
    f32* w34;           // offset 0x34
    s32* free;          // offset 0x38
    RVec3 gravity;      // offset 0x3C
    PStick* sticks;     // offset 0x48
    PAnchor* anchors;   // offset 0x4C
    PLink* links;       // offset 0x50
    f32 dt;             // offset 0x54
    RVec3 org;          // offset 0x58
    RVec3 up;           // offset 0x64
};

// The handle panelvol holds: a PSys with nothing added.
class PSysObj : public PSys {
public:
    PSysObj(int nPart, int nStick, int nAnchor, int nLink) : PSys(nPart, nStick, nAnchor, nLink) {}
    ~PSysObj(void) {}
};

ModuleTag lbl_8055E7C0;
UnkStaticFFFF lbl_8055E7C8;

extern f32 __float_epsilon[];  // FLT_EPSILON

void* operator new(size_t size, const char* name);
void* operator new[](size_t size, const char* name);
void operator delete(void* p);
void operator delete[](void* p);

extern "C" {
double sqrt(double x);
void fn_801C1218(PSys* s);
void RelaxPhysicsConstraints(PSys* s);
void fn_801C1320(PSys* s);
void fn_801C1B60(PSys* s);
void fn_801C2B9C(RVec3* out, const RVec3* a, const RVec3* d, f32 k);
void fn_80144D64(RVec3* d, const RVec3* s);
void fn_80144CD0(RVec3* out, const RVec3* p, const RMtx* m);
void fn_80144DAC(RVec3* d, const RVec3* s);
f32 GetAbsoluteValue(f32 x);
void fn_801BFD34(RVec3* out, const RVec3* v, const RMtx* m);
void fn_801C0E60(RVec3* out, const RVec3* a, const RVec3* b);
f32 fn_801C0E44(const RVec3* v);
void DrawLineSegment(const RVec3* a, const RVec3* b, u32 color, f32 width);
void ScaleVector(RVec3* out, const RVec3* v, f32 s);
}
f32 Max(f32 a, f32 b);

PSys::PSys(int nPart, int nStick, int nAnchor, int nLink) {
    int sb = nStick * sizeof(PStick);
    maxStick = nStick;
    maxPart = nPart;
    int ab = nAnchor * sizeof(PAnchor);
    maxAnchor = nAnchor;
    maxLink = nLink;
    mem = new ("psys_mem") u8[ab + sb + (nLink * sizeof(PLink) + nPart * 0x30)];
    u8* p = mem;
    pos = (RVec3*)p;
    p += nPart * sizeof(RVec3);
    old = (RVec3*)p;
    p += nPart * sizeof(RVec3);
    acc = (RVec3*)p;
    p += nPart * sizeof(RVec3);
    w30 = (f32*)p;
    p += nPart * sizeof(f32);
    w34 = (f32*)p;
    p += nPart * sizeof(f32);
    free = (s32*)p;
    p += nPart * sizeof(s32);
    sticks = (PStick*)p;
    p += sb;
    anchors = (PAnchor*)p;
    p += ab;
    if (nLink > 0) {
        links = (PLink*)p;
    } else {
        links = 0;
    }
    this->nPart = 0;
    this->nStick = 0;
    this->nAnchor = 0;
    this->nLink = 0;
    dt = 1.0f / 60.0f;
    gravity.x = 0.0f;
    gravity.y = -9.81f;
    gravity.z = 0.0f;
    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;
    org.x = 0.0f;
    org.y = 0.0f;
    org.z = 0.0f;
}

PSys::~PSys(void) { delete[] mem; }

static inline void AddTo(RVec3* out, const RVec3* v) {
    out->x += v->x;
    out->y += v->y;
    out->z += v->z;
}

static inline void Set(RVec3* out, const RVec3* v) {
    out->x = v->x;
    out->y = v->y;
    out->z = v->z;
}


static inline void Sub(RVec3* out, const RVec3* a, const RVec3* b) {
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
}


static inline void AddPart(PSys* s, const RVec3* p, f32 b, f32 a) {
    int i = s->nPart++;
    Set(&s->pos[i], p);
    Set(&s->old[i], p);
    RVec3* q = &s->acc[i];
    q->x = 0.0f;
    q->y = 0.0f;
    q->z = 0.0f;
    s->w30[i] = a;
    s->w34[i] = b;
    s->free[i] = 1;
}

static inline void AddStick(PSys* s, s32 a, s32 b, f32 extra, f32 stiff) {
    PStick* k = &s->sticks[s->nStick++];
    k->a = a;
    k->b = b;
    f32 distance = PSVECDistance((const Vec*)&s->pos[a], (const Vec*)&s->pos[b]);
    f64 absStiff = __fabs(stiff);
    k->rest = extra + distance;
    f32 roundedStiff = absStiff;
    k->stiff = roundedStiff;
    k->slack = stiff < -0.001f;
}

// Reconstructed from the target: the name and the split into a helper are unproven.
// dst = transpose of m's rotation applied to src (src may be dst).

static inline void MulRotT(RVec3* dst, const RVec3& src, const RMtx* m) {
    if (dst == &src) {
        f32 x = Dot3(src.x, m->rot.x.x, src.y, m->rot.x.y, src.z, m->rot.x.z);
        f32 y = Dot3(src.x, m->rot.y.x, src.y, m->rot.y.y, src.z, m->rot.y.z);
        f32 z = Dot3(src.x, m->rot.z.x, src.y, m->rot.z.y, src.z, m->rot.z.z);
        dst->x = x;
        dst->y = y;
        dst->z = z;
    } else {
        dst->x = Dot3(src.x, m->rot.x.x, src.y, m->rot.x.y, src.z, m->rot.x.z);
        dst->y = Dot3(src.x, m->rot.y.x, src.y, m->rot.y.y, src.z, m->rot.y.z);
        dst->z = Dot3(src.x, m->rot.z.x, src.y, m->rot.z.y, src.z, m->rot.z.z);
    }
}

static inline void AddAnchor(PSys* s, s32 idx, const RMtx* m, const RVec3* at) {
    PAnchor* a = &s->anchors[s->nAnchor++];
    a->on = 1;
    a->idx = idx;
    a->mtx = m;
    Set(&a->local, at);
    s->free[idx] = 0;
}

// Reconstructed from the target: the name and the split into a helper are unproven.
static inline void AddLink(PSys* s, s32 a, s32 b, f32 c, const RVec3* axis, const void* g) {
    PLink* k = &s->links[s->nLink++];
    k->a = a;
    k->b = b;
    k->c = c;
    k->d = axis->x;
    k->e = axis->y;
    k->f = axis->z;
    k->g = g;
}

// Reconstructed from the target: the name and the split into a helper are unproven.
// Anchors particle idx to frame m where it now is (at, in world space).
static inline void AddAnchorAt(PSys* s, s32 idx, const RMtx* m, const RVec3* at) {
    RVec3 d;
    Sub(&d, at, &m->pos);
    MulRotT(&d, d, m);
    AddAnchor(s, idx, m, &d);
}

extern "C" {

void fn_801C1218(PSys* s) {
    f32 damp;
    f32 keep;
    keep = 1.995f;
    damp = -0.995f;
    for (int i = 0; i < s->nPart; i++) {
        RVec3* p = &s->pos[i];
        RVec3* o = &s->old[i];
        RVec3* a = &s->acc[i];
        RVec3 t = *p;
        p->x *= keep;
        p->y *= keep;
        p->z *= keep;
        p->x += o->x * damp;
        p->y += o->y * damp;
        p->z += o->z * damp;
        f32 dt = s->dt;
        f32 dt2 = dt * dt;
        p->x += a->x * dt2;
        p->y += a->y * dt2;
        p->z += a->z * dt2;
        o->x = t.x;
        o->y = t.y;
        o->z = t.z;
    }
}

void fn_801C1320(PSys* s) {
    for (int i = 0; i < s->nPart; i++) {
        Set(&s->acc[i], &s->gravity);
    }
}


// dst = rotation of m applied to src, with the aliasing guard of the inline.
static inline void MulRot(RVec3* dst, const RVec3& src, const RMtx* m) {
    if (dst == &src) {
        f32 x = Dot3(src.x, m->rot.x.x, src.y, m->rot.y.x, src.z, m->rot.z.x);
        f32 y = Dot3(src.x, m->rot.x.y, src.y, m->rot.y.y, src.z, m->rot.z.y);
        f32 z = Dot3(src.x, m->rot.x.z, src.y, m->rot.y.z, src.z, m->rot.z.z);
        dst->x = x;
        dst->y = y;
        dst->z = z;
    } else {
        dst->x = Dot3(src.x, m->rot.x.x, src.y, m->rot.y.x, src.z, m->rot.z.x);
        dst->y = Dot3(src.x, m->rot.x.y, src.y, m->rot.y.y, src.z, m->rot.z.y);
        dst->z = Dot3(src.x, m->rot.x.z, src.y, m->rot.y.z, src.z, m->rot.z.z);
    }
}

// dst = m applied to src (rotation, then the frame's position).
static inline void Transform(RVec3* dst, const RVec3& src, const RMtx* m) {
    MulRot(dst, src, m);
    AddTo(dst, &m->pos);
}

// Constraint relaxation, two passes: anchored particles snap to their frames, axis links pull their two particles
// along the link's frame axis, sticks restore their rest length (slack sticks only resist stretching), and
// particles below the ground plane are pushed back out, losing their normal velocity and some of the rest
// to friction.
void RelaxPhysicsConstraints(PSys* s) {
    int pass;
    int i;
    RVec3 axis;
    RVec3 d;
    RVec3 proj;
    RVec3 d2;
    RVec3 v;
    RVec3 r;
    for (pass = 0; pass < 2; pass++) {
        for (i = 0; i < s->nAnchor; i++) {
            PAnchor* a = &s->anchors[i];
            if (a->on) {
                Transform(&s->pos[a->idx], a->local, a->mtx);
            }
        }
        for (i = 0; i < s->nLink; i++) {
            PLink* l = &s->links[i];
            RVec3* pa = &s->pos[l->a];
            RVec3* pb = &s->pos[l->b];
            f32 wb;
            f32 wa;
            wb = s->w34[l->b];
            wa = s->w34[l->a];
            if (!s->free[l->a]) {
                wb = 0.01f;
            }
            if (!s->free[l->b]) {
                wa = 0.01f;
            }
            MulRot(&axis, *(RVec3*)&l->d, (const RMtx*)l->g);
            Sub(&d, pb, pa);
            f32 dot = PSVECDotProduct((const Vec*)&axis, (const Vec*)&d);
            TScale(&proj, &axis, dot);
            f32 len = PSVECMag((const Vec*)&proj);
            f32 den = len * (wb + wa);
            den = den > 0.0001f ? den : 0.0001f;
            f32 k = l->c * len / den;
            TAddS(pa, pa, &proj, wb * k);
            TAddS(pb, pb, &proj, -wa * k);
        }
        for (i = 0; i < s->nStick; i++) {
            PStick* st = &s->sticks[i];
            RVec3* pa = &s->pos[st->a];
            RVec3* pb = &s->pos[st->b];
            f32 wb = s->w34[st->b];
            f32 wa = s->w34[st->a];
            if (!s->free[st->a]) {
                wb = 0.01f;
            }
            if (!s->free[st->b]) {
                wa = 0.01f;
            }
            Sub(&d2, pb, pa);
            f32 len = PSVECMag((const Vec*)&d2);
            f32 den = len * (wb + wa);
            den = den > 0.0001f ? den : 0.0001f;
            f32 k = st->stiff * (len - st->rest) / den;
            if (!st->slack || k > 0.0f) {
                TAddS(pa, pa, &d2, wb * k);
                TAddS(pb, pb, &d2, -wa * k);
            }
        }
        for (i = 0; i < s->nPart; i++) {
            RVec3* p = &s->pos[i];
            Sub(&v, p, &s->old[i]);
            Sub(&r, p, &s->org);
            f32 h = PSVECDotProduct((const Vec*)&r, (const Vec*)&s->up) - s->w30[i];
            if (h < 0.0f) {
                TAddS(p, p, &s->up, -h);
                TAddS(&v, &v, &s->up, -PSVECDotProduct((const Vec*)&s->up, (const Vec*)&v));
                f32 vv = PSVECDotProduct((const Vec*)&v, (const Vec*)&v);
                if (vv > 0.00001f * 0.00001f) {
                    f32 f = 0.0050000004f / (f32)sqrt(vv);
                    f = 1.0f < f ? 1.0f : f;
                    TAddS(p, p, &v, -f);
                } else {
                    p->x = p->x - v.x;
                    p->y = p->y - v.y;
                    p->z = p->z - v.z;
                }
            }
        }
    }
}

void fn_801C1B60(PSys* s) {
    fn_801C1218(s);
    RelaxPhysicsConstraints(s);
    fn_801C1320(s);
}

void fn_801C1B9C(void) {}

void fn_801C1BA0(void) {}

PSysObj* fn_801C1BA4(int nPart, int nStick, int nAnchor) {
    return new ("ppsys") PSysObj(nPart, nStick, nAnchor, 0);
}

PSysObj* fn_801C1C1C(const PSysDesc* d) { return new ("ppsys") PSysObj(d->nVerts, d->nEdges, d->nPins, d->nLinks); }

void fn_801C1C7C(PSysObj* s) { delete s; }

void fn_801C1CBC(PSys* s, int nv, const PVertDesc* v, int ne, const PEdgeDesc* e, int np, const PPinDesc* p) {
    int i;
    s->nPart = 0;
    s->nStick = 0;
    s->nAnchor = 0;
    s->nLink = 0;
    for (i = 0; i < nv; i++, v++) {
        AddPart(s, &v->pos, v->w34, v->w30);
    }
    for (i = 0; i < ne; i++) {
        f32 stiff = e[i].stiff;
        if ((f32)__fabs(stiff) <= __float_epsilon[0]) {
            stiff = 1.0f;
        }
        AddStick(s, e[i].a, e[i].b, e[i].extra, stiff);
    }
    for (i = 0; i < np; i++, p++) {
        if (p->at) {
            const RMtx* matrix = p->mtx;
            AddAnchorAt(s, p->idx, matrix, p->at);
        } else {
            const s32 index = p->idx;
            const RMtx* matrix = p->mtx;
            const RVec3* point = &s->pos[index];
            AddAnchorAt(s, index, matrix, point);
        }
    }
}

void fn_801C2170(PSys* s, const PSysDesc* d, const void* owner) {
    int i;
    s->nPart = 0;
    s->nStick = 0;
    s->nAnchor = 0;
    s->nLink = 0;
    i = 0;
    if (d->nVerts > 0) {
        for (; i < d->nVerts; i++) {
            const PVertDesc* v = &d->verts[i];
            RVec3 p;
            Transform(&p, v->pos, (const RMtx*)owner);
            AddPart(s, &p, v->w34, v->w30);
        }
    }
    for (i = 0; i < d->nEdges; i++) {
        const PEdgeDesc* e = &d->edges[i];
        AddStick(s, e->a, e->b, e->extra, e->stiff);
    }
    for (i = 0; i < d->nPins; i++) {
        AddAnchor(s, d->pins[i].idx, (const RMtx*)owner, d->pins[i].at);
    }
    for (i = 0; i < d->nLinks; i++) {
        const PLink* l = &d->links[i];
        AddLink(s, l->a, l->b, l->c, (const RVec3*)&l->d, owner);
    }
}

// Gives every particle the velocity of a body moving with 'vel' and spinning with 'avel' about 'at'.
/* Helper name unproven: gives every particle the velocity of a moving, spinning body. */
static inline void SetBodyVelocity(PSys* s, const RVec3* at, const RVec3* avel, const RVec3* vel) {
    RVec3 r;
    for (int i = 0; i < s->nPart; i++) {
        RVec3 v;
        Sub(&r, &s->pos[i], at);
        PSVECCrossProduct((const Vec*)avel, (const Vec*)&r, (Vec*)&v);
        AddTo(&v, vel);
        TAddS(&s->old[i], &s->pos[i], &v, -(1.0f / 60.0f));
    }
}

void SetPanelVelocity(PSys* s, const RVec3* vel, const RVec3* at, const RVec3* avel) {
    SetBodyVelocity(s, at, avel, vel);
}

/* Helper name unproven: accessor for the particle count (a getter; the call-site value goes through it). */
static inline s32 PSysCount(PSys* s) {
    return s->nPart;
}

}
template <class T>
/* Helper name unproven: the address of element i; the accessor boundary is needed (in place: fn_801C2694 100 -> 99.69) */
static inline T* ElemAt(T* p, int i) {
    return &p[i];
}
extern "C" {

/* Helper name unproven. */
static inline void ApplyAcceleration(PSys* s, const RVec3* a) {
    RVec3* acc;
    int i;
    for (i = 0; i < s->nPart; i++) {
        acc = &s->acc[i];
        AddTo(acc, a);
    }
}

void fn_801C2694(PSys* s, RVec3* out, s32* n, const RVec3* org, const RVec3* up, const RVec3* f, void*) {
    s->org = *org;
    s->up = *up;
    RVec3 a;
    TScale(&a, f, 0.0110011f);
    ApplyAcceleration(s, &a);
    fn_801C1B60(s);
    s32 k = PSysCount(s);
    for (int j = 0; j < s->nPart; j++) {
        Set(out, ElemAt(s->pos, j));
        out++;
    }
    *n = k;
}

void fn_801C27D8(PSys* s, const RVec3* org, const RVec3* up, const RVec3* f, void*) {
    s->org = *org;
    s->up = *up;
    RVec3 a;
    TScale(&a, f, 0.0110011f);
    for (int i = 0; i < s->nPart; i++) {
        AddTo(&s->acc[i], &a);
    }
    fn_801C1B60(s);
}

// Keeps particles [first, last) out of a box (frame m, half extents half): a particle that ends the step inside
// is pushed back out through the face it came in by. Optionally returns the weighted mean of the pushed
// particles (center) and their accumulated push (push).
static inline int CountOrAll(int n, PSys* s) {
    if (n < 0) {
        n = s->nPart;
    }
    return n;
}

// The body of fn_801C28A8 (inline, name unproven): its vectors are declared where they are constructed; as an
// inline body their stack slots ascend in construction order (sum, force, was, p, q, prev, v, d), as in retail.
static inline void BoxPush(PSys* s, const RMtx* m, const RVec3* half, const RVec3* vel, const RVec3* spin, int first, int last,
                 RVec3* center, RVec3* push) {
    int n = last;
    n = CountOrAll(n, s);
    VPos sum(0.0f, 0.0f, 0.0f);
    VPos force(0.0f, 0.0f, 0.0f);
    f32 total = 0.0f;
    for (int i = first; i < n; i++) {
        if (s->free[i] == 0) {
            continue;
        }
        f32 w = s->w30[i];
        f32 ex = 0.254f + (half->x + w);
        f32 ey = 0.254f + (half->y + w);
        f32 ez = 0.254f + (half->z + w);
        RVec3 was;
        fn_80144D64(&was, &s->pos[i]);
        Vec3Storage p;
        fn_80144CD0(&p, &was, m);
        Vec3Storage q;
        Vec3Storage prev;
        RVec3 v;
        fn_80144D64(&v, vel);
        fn_801C2B9C(&prev, &s->old[i], &v, 0.016666668f);
        fn_80144CD0(&q, &prev, m);
        if (GetAbsoluteValue(p.x) < ex && GetAbsoluteValue(p.y) < ey && GetAbsoluteValue(p.z) < ez) {
            if (GetAbsoluteValue(q.x) > -0.05f + ex) {
                p.x = p.x >= 0.0f ? ex : -ex;
            }
            if (GetAbsoluteValue(q.y) >= -0.05f + ey) {
                if (p.y > 0.0f) {
                    p.y = ey;
                } else {
                    p.y = -ey;
                }
            }
            if (GetAbsoluteValue(q.z) >= -0.05f + ez) {
                if (p.z > 0.0f) {
                    p.z = ez;
                } else {
                    p.z = -ez;
                }
            }
            fn_801BFD34(&s->pos[i], &p, m);
            Vec3Storage d;
            fn_801C0E60(&d, &was, &s->pos[i]);
            f32 k = Max(fn_801C0E44(&d), 0.00001f);
            fn_801C2B9C(&force, &force, &d, 1000.0f * s->w34[i]);
            fn_801C2B9C(&sum, &sum, &s->pos[i], k);
            total += k;
        }
    }
    if (center) {
        ScaleVector(center, &sum, 1.0f / Max(total, 0.000001f));
    }
    if (push) {
        fn_80144DAC(push, &force);
    }
}

void fn_801C28A8(PSys* s, const RMtx* m, const RVec3* half, const RVec3* vel, const RVec3* spin, int first, int last,
                 RVec3* center, RVec3* push) {
    BoxPush(s, m, half, vel, spin, first, last, center, push);
}

void fn_801C2B9C(RVec3* out, const RVec3* a, const RVec3* d, f32 k) {
    out->x = a->x + d->x * k;
    out->y = a->y + d->y * k;
    out->z = a->z + d->z * k;
}

void fn_801C2BDC(PSys* s, s32* n, RVec3** pos, RVec3** old) {
    *n = s->nPart;
    *pos = s->pos;
    *old = s->old;
}

// Debug draw: each stick as a line between its two particles, carried into the frame m.
void fn_801C2BF8(PSys* s, const RMtx* m) {
    u32 col;
    int n = s->nStick;
    int i = 0;
    if (n > 0) {
        col = lbl_8055E7C8.value;
        for (; i < n; i++) {
            PStick* st = &s->sticks[i];
            int ia = st->a;
            int ib = st->b;
            RVec3 a = s->pos[ia];
            RVec3 b = s->pos[ib];
            RVec3 wa;
            RVec3 wb;
            MulRot(&wa, a, m);
            AddTo(&wa, &m->pos);
            MulRot(&wb, b, m);
            AddTo(&wb, &m->pos);
            DrawLineSegment(&wa, &wb, col, 0.04f);
        }
    }
}

}  // extern "C"
