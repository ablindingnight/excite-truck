// Point-particle systems (0x801C109C-0x801C2F58): "ppsys", the Verlet cloth/strip solver behind the loose
// panels (panelvol). Particles (position, previous position, acceleration, two per-particle weights and a
// free flag) are joined by distance sticks and pinned to moving frames by anchors; a step integrates,
// relaxes the constraints and resets the accelerations to gravity. Names are guesses apart from the strings.
// Talks to: panelvol (the user) and modeinl's shared helpers.
#include "game/common.h"
#include "game/vecmul.h"
#include "game/dbgdraw.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/units.h"
#include <revolution/MTX/vec.h>
#include "game/rvec.h"
#include "game/vpos.h"
#include <math.h>

// The vector with retail's out-of-line empty default constructor (game/vec3_init.h's Vec3Storage), declared here on
// the particle system's RVec3.
struct Vec3Storage : RVec3 {
    Vec3Storage(void);
};
#include "game/rmtx.h"
#include "game/psys.h"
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
    RVec3 d;    // offset 0xC
    const void* g;    // offset 0x18
};

// Setup records.
struct PVertDesc {
    RVec3 pos;  // offset 0x0
    f32 mass;    // offset 0xC
    f32 collision_radius;    // offset 0x10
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
    const RVec3& Pos(int i) const { return pos[i]; }  /* Helper name unproven */
    s32 Count(void) const { return nPart; }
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
    f32* collision_radii;           // offset 0x30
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


extern f32 __float_epsilon[];  // FLT_EPSILON

void* operator new(size_t size, const char* name);
void* operator new[](size_t size, const char* name);
void operator delete(void* p);
void operator delete[](void* p);

extern "C" {
void IntegratePSys(PSys* sys);
void RelaxPhysicsConstraints(PSys* sys);
void ResetPSysAccel(PSys* sys);
void StepPSys(PSys* sys);
void AddScaledVec3(RVec3* out, const RVec3* a, const RVec3* d, f32 k);
void fn_80144D64(RVec3* dest, const RVec3* src);
void InverseTransformPoint(ValVec3* out, const ValVec3* p, const RMtx* m);
void CopyVec3(ValVec3* d, const ValVec3* s);
f32 GetAbsoluteValue(f32 x);
void TransformPointByMtx(RVec3* out, const RVec3* v, const RMtx* m);
void SubtractVec3(ValVec3* out, const RVec3* a, const RVec3* b);
f32 GetVec3SquaredLength(const ValVec3* v);
void ScaleVector(RVec3* out, const RVec3* v, f32 s);
}
f32 Max(f32 a, f32 b);

PSys::PSys(int nPart, int nStick, int nAnchor, int nLink) {
    int stick_bytes = nStick * sizeof(PStick);
    maxStick = nStick;
    maxPart = nPart;
    int anchor_bytes = nAnchor * sizeof(PAnchor);
    maxAnchor = nAnchor;
    maxLink = nLink;
    mem = new ("psys_mem") u8[anchor_bytes + stick_bytes + (nLink * sizeof(PLink) + nPart * 0x30)];
    u8* cursor = mem;
    pos = (RVec3*)cursor;
    cursor += nPart * sizeof(RVec3);
    old = (RVec3*)cursor;
    cursor += nPart * sizeof(RVec3);
    acc = (RVec3*)cursor;
    cursor += nPart * sizeof(RVec3);
    collision_radii = (f32*)cursor;
    cursor += nPart * sizeof(f32);
    w34 = (f32*)cursor;
    cursor += nPart * sizeof(f32);
    free = (s32*)cursor;
    cursor += nPart * sizeof(s32);
    sticks = (PStick*)cursor;
    cursor += stick_bytes;
    anchors = (PAnchor*)cursor;
    cursor += anchor_bytes;
    if (nLink > 0) {
        links = (PLink*)cursor;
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

static inline void AddPart(PSys* sys, const RVec3* position, f32 b, f32 collision_radius) {
    int i = sys->nPart++;
    CopyVec(&sys->pos[i], position);
    CopyVec(&sys->old[i], position);
    RVec3* acceleration = &sys->acc[i];
    acceleration->x = 0.0f;
    acceleration->y = 0.0f;
    acceleration->z = 0.0f;
    sys->collision_radii[i] = collision_radius;
    sys->w34[i] = b;
    sys->free[i] = 1;
}

static inline void AddStick(PSys* sys, s32 part_a, s32 part_b, f32 extra, f32 stiff) {
    PStick* stick = &sys->sticks[sys->nStick++];
    stick->a = part_a;
    stick->b = part_b;
    f32 distance = PSVECDistance(&sys->pos[part_a], &sys->pos[part_b]);
    stick->rest = extra + distance;
    stick->stiff = AbsFloat(stiff);
    stick->slack = stiff < -0.001f;
}
static inline void AddAnchor(PSys* sys, s32 part_index, const RMtx* anchor_frame, const RVec3* local_point) {
    PAnchor* anchor = &sys->anchors[sys->nAnchor++];
    anchor->on = 1;
    anchor->idx = part_index;
    anchor->mtx = anchor_frame;
    CopyVec(&anchor->local, local_point);
    sys->free[part_index] = 0;
}

// Reconstructed from the target: the name and the split into a helper are unproven.
static inline void AddLink(PSys* sys, s32 part_a, s32 part_b, f32 c, const RVec3* axis, const void* g) {
    PLink* link = &sys->links[sys->nLink++];
    link->a = part_a;
    link->b = part_b;
    link->c = c;
    link->d.x = axis->x;
    link->d.y = axis->y;
    link->d.z = axis->z;
    link->g = g;
}

// Reconstructed from the target: the name and the split into a helper are unproven.
// Anchors particle idx to frame m where it now is (at, in world space).
static inline void AddAnchorAt(PSys* sys, s32 part_index, const RMtx* anchor_frame, const RVec3* world_point) {
    RVec3 d;
    SubVec(&d, world_point, &anchor_frame->pos);
    // d = transpose of m's rotation applied to d.
    f32 x = Dot3(d.x, anchor_frame->rot.x.x, d.y, anchor_frame->rot.x.y, d.z, anchor_frame->rot.x.z);
    f32 y = Dot3(d.x, anchor_frame->rot.y.x, d.y, anchor_frame->rot.y.y, d.z, anchor_frame->rot.y.z);
    f32 z = Dot3(d.x, anchor_frame->rot.z.x, d.y, anchor_frame->rot.z.y, d.z, anchor_frame->rot.z.z);
    d.x = x;
    d.y = y;
    d.z = z;
    AddAnchor(sys, part_index, anchor_frame, &d);
}

extern "C" {

void IntegratePSys(PSys* sys) {
    f32 damp;
    f32 keep;
    keep = 1.995f;
    damp = -0.995f;
    for (int i = 0; i < sys->nPart; i++) {
        RVec3* position = &sys->pos[i];
        RVec3* previous_position = &sys->old[i];
        RVec3* acceleration = &sys->acc[i];
        RVec3 t = *position;
        position->x *= keep;
        position->y *= keep;
        position->z *= keep;
        position->x += previous_position->x * damp;
        position->y += previous_position->y * damp;
        position->z += previous_position->z * damp;
        f32 dt = sys->dt;
        f32 dt2 = dt * dt;
        position->x += acceleration->x * dt2;
        position->y += acceleration->y * dt2;
        position->z += acceleration->z * dt2;
        *previous_position = t;
    }
}

void ResetPSysAccel(PSys* sys) {
    for (int i = 0; i < sys->nPart; i++) {
        CopyVec(&sys->acc[i], &sys->gravity);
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
void RelaxPhysicsConstraints(PSys* sys) {
    int pass;
    int i;
    RVec3 axis;
    RVec3 d;
    RVec3 proj;
    RVec3 d2;
    RVec3 v;
    RVec3 r;
    for (pass = 0; pass < 2; pass++) {
        for (i = 0; i < sys->nAnchor; i++) {
            PAnchor* a = &sys->anchors[i];
            if (a->on) {
                Transform(&sys->pos[a->idx], a->local, a->mtx);
            }
        }
        for (i = 0; i < sys->nLink; i++) {
            PLink* link = &sys->links[i];
            RVec3* pa = &sys->pos[link->a];
            RVec3* pb = &sys->pos[link->b];
            f32 wb = sys->w34[link->b];
            f32 wa = sys->w34[link->a];
            if (!sys->free[link->a]) {
                wb = 0.01f;
            }
            if (!sys->free[link->b]) {
                wa = 0.01f;
            }
            MulRot(&axis, link->d, (const RMtx*)link->g);
            SubVec(&d, pb, pa);
            f32 dot = PSVECDotProduct(&axis, &d);
            TScale(&proj, &axis, dot);
            f32 len = PSVECMag(&proj);
            f32 den = len * (wb + wa);
            den = den > 0.0001f ? den : 0.0001f;
            f32 k = link->c * len / den;
            TAddS(pa, pa, &proj, wb * k);
            TAddS(pb, pb, &proj, -wa * k);
        }
        for (i = 0; i < sys->nStick; i++) {
            PStick* st = &sys->sticks[i];
            RVec3* pa = &sys->pos[st->a];
            RVec3* pb = &sys->pos[st->b];
            f32 wb = sys->w34[st->b];
            f32 wa = sys->w34[st->a];
            if (!sys->free[st->a]) {
                wb = 0.01f;
            }
            if (!sys->free[st->b]) {
                wa = 0.01f;
            }
            SubVec(&d2, pb, pa);
            f32 len = PSVECMag(&d2);
            f32 den = len * (wb + wa);
            den = den > 0.0001f ? den : 0.0001f;
            f32 k = st->stiff * (len - st->rest) / den;
            if (!st->slack || k > 0.0f) {
                TAddS(pa, pa, &d2, wb * k);
                TAddS(pb, pb, &d2, -wa * k);
            }
        }
        for (i = 0; i < sys->nPart; i++) {
            RVec3* p = &sys->pos[i];
            SubVec(&v, p, &sys->old[i]);
            SubVec(&r, p, &sys->org);
            f32 h = PSVECDotProduct(&r, &sys->up) - sys->collision_radii[i];
            if (h < 0.0f) {
                TAddS(p, p, &sys->up, -h);
                TAddS(&v, &v, &sys->up, -PSVECDotProduct(&sys->up, &v));
                f32 vv = PSVECDotProduct(&v, &v);
                if (vv > 0.00001f * 0.00001f) {
                    f32 f = 0.0050000004f / (f32)sqrt(vv);
                    f = 1.0f < f ? 1.0f : f;
                    TAddS(p, p, &v, -f);
                } else {
                    SubVec(p, p, &v);
                }
            }
        }
    }
}

void StepPSys(PSys* sys) {
    IntegratePSys(sys);
    RelaxPhysicsConstraints(sys);
    ResetPSysAccel(sys);
}

void PSysBegin(void) {}

void PSysEnd(void) {}

PSysObj* CreatePSysObj(int nPart, int nStick, int nAnchor) {
    return new ("ppsys") PSysObj(nPart, nStick, nAnchor, 0);
}

PSysObj* CreatePSysObjFromDesc(const PSysDesc* desc) { return new ("ppsys") PSysObj(desc->nVerts, desc->nEdges, desc->nPins, desc->nLinks); }

void DeletePSysObj(PSysObj* sys) { delete sys; }

void InitPSys(PSys* sys, int vertex_count, const PVertDesc* vertices, int edge_count, const PEdgeDesc* edges, int pin_count, const PPinDesc* pins) {
    int i;
    sys->nPart = 0;
    sys->nStick = 0;
    sys->nAnchor = 0;
    sys->nLink = 0;
    for (i = 0; i < vertex_count; i++, vertices++) {
        AddPart(sys, &vertices->pos, vertices->mass, vertices->collision_radius);
    }
    for (i = 0; i < edge_count; i++) {
        f32 stiff = edges[i].stiff;
        if ((f32)__fabs(stiff) <= __float_epsilon[0]) {
            stiff = 1.0f;
        }
        AddStick(sys, edges[i].a, edges[i].b, edges[i].extra, stiff);
    }
    for (i = 0; i < pin_count; i++, pins++) {
        if (pins->at) {
            const RMtx* matrix = pins->mtx;
            AddAnchorAt(sys, pins->idx, matrix, pins->at);
        } else {
            const s32 index = pins->idx;
            const RMtx* matrix = pins->mtx;
            const RVec3* point = &sys->pos[index];
            AddAnchorAt(sys, index, matrix, point);
        }
    }
}

void InitPSysFromDesc(PSys* sys, const PSysDesc* desc, const void* owner) {
    int i;
    sys->nPart = 0;
    sys->nStick = 0;
    sys->nAnchor = 0;
    sys->nLink = 0;
    for (i = 0; i < desc->nVerts; i++) {
        const PVertDesc* vertex = &desc->verts[i];
        const RMtx* m = (const RMtx*)owner;
        RVec3 p;
        Transform(&p, vertex->pos, m);
        AddPart(sys, &p, vertex->mass, vertex->collision_radius);
    }
    for (i = 0; i < desc->nEdges; i++) {
        const PEdgeDesc* edge = &desc->edges[i];
        AddStick(sys, edge->a, edge->b, edge->extra, edge->stiff);
    }
    for (i = 0; i < desc->nPins; i++) {
        AddAnchor(sys, desc->pins[i].idx, (const RMtx*)owner, desc->pins[i].at);
    }
    for (i = 0; i < desc->nLinks; i++) {
        const PLink* link = &desc->links[i];
        AddLink(sys, link->a, link->b, link->c, &link->d, owner);
    }
}

// Gives every particle the velocity of a body moving with 'vel' and spinning with 'avel' about 'at'.
// Inline boundary supported by MWCC stack allocation: two Vec slots swap 8/20; stack+GPR replay has zero leftovers, relative-order window agrees, three controls and six helper-free misses.
// Original helper structure and name unconfirmed.
static inline void SetBodyVelocity(PSys* sys, const RVec3* vel, const RVec3* center, const RVec3* avel) {
    for (int i = 0; i < sys->nPart; i++) {
        RVec3 r;
        RVec3 v;
        SubVec(&r, &sys->pos[i], center);
        PSVECCrossProduct(avel, &r, &v);
        AddTo(&v, vel);
        TAddS(&sys->old[i], &sys->pos[i], &v, -(1.0f / 60.0f));
    }
}

void SetPanelVelocity(PSys* sys, const RVec3* vel, const RVec3* center, const RVec3* avel) {
    SetBodyVelocity(sys, vel, center, avel);
}

/* Helper name unproven. */
static inline void ApplyAcceleration(PSys* sys, const RVec3* acceleration) {
    for (int i = 0; i < sys->nPart; i++) {
        AddTo(&sys->acc[i], acceleration);
    }
}

void StepPSysAndGetPoints(PSys* sys, RVec3* out, s32* point_count, const RVec3& org, const RVec3& up, const RVec3& push, const RVec3&) {
    sys->org = org;
    sys->up = up;
    RVec3 acceleration;
    TScale(&acceleration, &push, 1.0f / Lb(200.0f));
    ApplyAcceleration(sys, &acceleration);
    StepPSys(sys);
    s32 k = sys->Count();
    for (int j = 0; j < sys->nPart; j++) {
        CopyVec(out, &sys->Pos(j));
        out++;
    }
    *point_count = k;
}

void StepPSysWithForce(PSys* sys, const RVec3& org, const RVec3& up, const RVec3& push, const RVec3&) {
    sys->org = org;
    sys->up = up;
    RVec3 acceleration;
    TScale(&acceleration, &push, 1.0f / Lb(200.0f));
    ApplyAcceleration(sys, &acceleration);
    StepPSys(sys);
}

// Keeps particles [first, last) out of a box (frame m, half extents half): a particle that ends the step inside
// is pushed back out through the face it came in by. Optionally returns the weighted mean of the pushed
// particles (center) and their accumulated push (push).
// The body of PushPSysFromBox (inline, name unproven): its vectors are declared where they are constructed; as an
// inline body their stack slots ascend in construction order (sum, force, was, p, q, prev, v, d), as in retail.
static inline void BoxPush(PSys* sys, const RMtx* box_frame, const RVec3& half, const RVec3& vel, int first, int last,
                 RVec3* center, RVec3* push) {
    if (last < 0) {
        last = sys->nPart;
    }
    VPos sum(0.0f, 0.0f, 0.0f);
    VPos force(0.0f, 0.0f, 0.0f);
    f32 total = 0.0f;
    for (int i = first; i < last; i++) {
        if (sys->free[i] == 0) {
            continue;
        }
        f32 w = sys->collision_radii[i];
        f32 ex = In(10.0f) + (half.x + w);
        f32 ey = In(10.0f) + (half.y + w);
        f32 ez = In(10.0f) + (half.z + w);
        RVec3 was;
        fn_80144D64(&was, &sys->pos[i]);
        Vec3Storage p;
        InverseTransformPoint(&p, &was, box_frame);
        Vec3Storage q;
        Vec3Storage prev;
        RVec3 v;
        fn_80144D64(&v, &vel);
        AddScaledVec3(&prev, &sys->old[i], &v, 1.0f / 60.0f);
        InverseTransformPoint(&q, &prev, box_frame);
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
            TransformPointByMtx(&sys->pos[i], &p, box_frame);
            Vec3Storage d;
            SubtractVec3(&d, &was, &sys->pos[i]);
            f32 k = Max(GetVec3SquaredLength(&d), 0.00001f);
            AddScaledVec3(&force, &force, &d, 1000.0f * sys->w34[i]);
            AddScaledVec3(&sum, &sum, &sys->pos[i], k);
            total += k;
        }
    }
    if (center) {
        ScaleVector(center, &sum, 1.0f / Max(total, 0.000001f));
    }
    if (push) {
        CopyVec3(push, &force);
    }
}

void PushPSysFromBox(PSys* sys, const RMtx* box_frame, const RVec3& half, const RVec3& vel, const RVec3& spin, int first, int last,
                 RVec3* center, RVec3* push) {
    BoxPush(sys, box_frame, half, vel, first, last, center, push);
}

void AddScaledVec3(RVec3* out, const RVec3* a, const RVec3* d, f32 k) {
    out->x = a->x + d->x * k;
    out->y = a->y + d->y * k;
    out->z = a->z + d->z * k;
}

void GetPSysParticles(PSys* sys, s32* part_count, RVec3** pos, RVec3** old) {
    *part_count = sys->nPart;
    *pos = sys->pos;
    *old = sys->old;
}

// Debug draw: each stick as a line between its two particles, carried into the frame m.
void DrawPSysSticks(PSys* sys, const RMtx* draw_frame) {
    u32 col;
    int n = sys->nStick;
    int i = 0;
    if (n > 0) {
        col = kRed;
        for (; i < n; i++) {
            PStick* st = &sys->sticks[i];
            int ia = st->a;
            int ib = st->b;
            RVec3 a = sys->pos[ia];
            RVec3 b = sys->pos[ib];
            RVec3 wa;
            RVec3 wb;
            Transform(&wa, a, draw_frame);
            Transform(&wb, b, draw_frame);
            DrawLineSegment(&wa, &wb, col, 0.04f);
        }
    }
}

}  // extern "C"
