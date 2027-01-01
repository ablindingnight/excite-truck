// Linked points simulate the motion of loose truck panels, flexible body parts, aerials and driver poses.
// A panel uses four corners joined by six edges. The truck's speed and spin give each corner its starting motion.
// Truck models vary. Some have aerials without flexible body points and some have neither.
// Placing a truck rebuilds its body and aerial points. Resetting a loose panel cuts its tie to its truck.
// Each step lasts 1/60 second. A point moves by 99.5 percent of its previous displacement plus its
// acceleration times the square of the time step. New points start with zero acceleration. Each step
// sets up gravity for the next one. Callers can add a push before stepping.
// Two passes adjust the points. Each pass places the pins, applies any directional links, adjusts edge
// lengths and tests the points against a plane. A pin can still move during the rest of the pass.
// Loose panels also test free corners against collision boxes. The previous position helps decide
// which faces can push a corner out. A corner deep inside on both steps can stay inside.
// Unused: fence ropes need posts of type wobble. No US course supplies them.
// Talks to: panelvol, sphcoll, carbody, carmesh, drivmod, phystask, psys.h.
#include "game/mem.h"
#include "game/common.h"
#include "game/vec3_inl.h"
#include "game/dbgdraw.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/units.h"
#include <revolution/MTX/vec.h>
#include "game/rvec.h"
#include <math.h>
#include "game/rmtx.h"
#include "game/psys.h"
#include "game/mathutil.h"
#include "game/vecmul.h"

// A distance constraint between two particles.
struct PStick {
    // a and b index the two particles.
    s32 a;      // offset 0x0
    s32 b;      // offset 0x4
    // Their distance when added, plus extra.
    f32 rest;   // offset 0x8
    u8 slack;   // offset 0xC: may shorten (rope) rather than stay rigid
    // Scales the correction: the absolute value of AddStick's stiffness, whose sign sets slack.
    f32 stiff;  // offset 0x10
};

// A particle pinned to a point in a moving frame.
struct PAnchor {
    // The pinned particle's index.
    s32 idx;          // offset 0x0
    const ValMatrix* mtx;  // offset 0x4
    RVec3 local;      // offset 0x8
    // Only ever set to 1.
    u8 on;            // offset 0x14
};

// Makes one "psys_mem" block for nPart particles (pos, old, acc, collision_radii, particle_masses, free), nStick
// sticks, nAnchor anchors and nLink links (links 0 if none), all empty; dt is 1/60 s, gravity -9.81 in y, up +y, org 0.
PSys::PSys(int nPart, int nStick, int nAnchor, int nLink) {
    int stick_bytes = nStick * sizeof(PStick);
    maxStick = nStick;
    maxPart = nPart;
    int anchor_bytes = nAnchor * sizeof(PAnchor);
    maxAnchor = nAnchor;
    maxLink = nLink;
    mem = new ("psys_mem") u8[anchor_bytes + stick_bytes +
                              (nLink * sizeof(PLink) + nPart * (3 * sizeof(RVec3) + 2 * sizeof(f32) + sizeof(s32)))];
    u8* cursor = mem;
    pos = (RVec3*)cursor;
    cursor += nPart * sizeof(RVec3);
    old = (RVec3*)cursor;
    cursor += nPart * sizeof(RVec3);
    acc = (RVec3*)cursor;
    cursor += nPart * sizeof(RVec3);
    collision_radii = (f32*)cursor;
    cursor += nPart * sizeof(f32);
    particle_masses = (f32*)cursor;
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
    gravity.y = -kGravity;
    gravity.z = 0.0f;
    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;
    org.x = 0.0f;
    org.y = 0.0f;
    org.z = 0.0f;
}

// Frees the single byte array shared by the particle data and constraints.
PSys::~PSys(void) { delete[] mem; }

// Adds the supplied vector to the destination in place.
static inline void AddTo(RVec3* out, const RVec3* v) {
    AddVec3(out, *out, *v);
}

// Appends a particle at position: copies it to pos and old, zeroes acc, stores collision_radius and b (particle_masses)
// and marks it free.
static inline void AddPart(PSys* sys, const RVec3* position, f32 b, f32 collision_radius) {
    int i = sys->nPart++;
    CopyVec(&sys->pos[i], position);
    CopyVec(&sys->old[i], position);
    RVec3* acceleration = &sys->acc[i];
    acceleration->x = 0.0f;
    acceleration->y = 0.0f;
    acceleration->z = 0.0f;
    sys->collision_radii[i] = collision_radius;
    sys->particle_masses[i] = b;
    sys->free[i] = 1;
}

// Appends a distance constraint between two particles using their
// initial separation plus extra; stiffness below -0.001 marks it slack.
static inline void AddStick(PSys* sys, s32 part_a, s32 part_b, f32 extra, f32 stiff) {
    PStick* stick = &sys->sticks[sys->nStick++];
    stick->a = part_a;
    stick->b = part_b;
    f32 distance = PSVECDistance(&sys->pos[part_a], &sys->pos[part_b]);
    stick->rest = extra + distance;
    stick->stiff = AbsFloat(stiff);
    stick->slack = stiff < -0.001f;
}
// AddAnchorAt and InitFromDesc pin a particle to a local point in the supplied frame.
static inline void AddAnchor(PSys* sys, s32 part_index, const ValMatrix* anchor_frame, const ValVec3* local_point) {
    PAnchor* anchor = &sys->anchors[sys->nAnchor++];
    anchor->on = 1;
    anchor->idx = part_index;
    anchor->mtx = anchor_frame;
    CopyVec<ValVec3>(&anchor->local, local_point);
    sys->free[part_index] = 0;
}

// Appends a particle pair with its coefficient, axis and frame pointer.
static inline void AddLink(PSys* sys, s32 part_a, s32 part_b, f32 c, const RVec3* axis, const ValMatrix* g) {
    PLink* link = &sys->links[sys->nLink++];
    link->a = part_a;
    link->b = part_b;
    link->c = c;
    link->d.x = axis->x;
    link->d.y = axis->y;
    link->d.z = axis->z;
    link->g = g;
}

// Converts the world point to the anchor frame before attaching the particle.
static inline void AddAnchorAt(PSys* sys, s32 part_index, const ValMatrix* anchor_frame, const ValVec3* world_point) {
    RVec3 d;
    InverseTransformPoint(&d, *world_point, anchor_frame);
    AddAnchor(sys, part_index, anchor_frame, &d);
}

// Verlet step for each of the nPart particles: pos = 1.995f * pos - 0.995f * old + acc * dt * dt, and old takes the
// previous pos. PSys::Step runs it before the constraint relaxation and the acceleration reset.
void PSys::Integrate(void) {
    for (int i = 0; i < nPart; i++) {
        RVec3* position = &pos[i];
        RVec3* previous_position = &old[i];
        RVec3* acceleration = &acc[i];
        RVec3 t = *position;
        ScaleVector(position, *position, 1.995f);
        position->AddScaled(*previous_position, -0.995f);
        f32 step_dt = dt;
        f32 dt2 = step_dt * step_dt;
        position->AddScaled(*acceleration, dt2);
        *previous_position = t;
    }
}

// Replaces every particle's acceleration with gravity.
void PSys::ResetAccel(void) {
    for (int i = 0; i < nPart; i++) {
        CopyVec(&acc[i], &gravity);
    }
}


// Adjust the points twice. Each pass places enabled pins on their moving frames, then reduces separation
// along each link axis and nudges edges toward their rest lengths. Slack edges resist only stretching.
// An edge or link can still move a pinned point. Lift each penetrating point to its radius above the plane
// and remove up to 5 mm of sideways travel. The previous position stays unchanged.
void PSys::RelaxConstraints(void) {
    int pass;
    int i;
    RVec3 axis;
    RVec3 d;
    RVec3 proj;
    RVec3 d2;
    RVec3 v;
    RVec3 r;
    for (pass = 0; pass < 2; pass++) {
        // Snap active anchors to their world transforms, then project directional link constraints.
        for (i = 0; i < nAnchor; i++) {
            PAnchor* a = &anchors[i];
            if (a->on) {
                TransformPointByMtx(&pos[a->idx], a->local, a->mtx);
            }
        }
        for (i = 0; i < nLink; i++) {
            PLink* link = &links[i];
            RVec3* pa = &pos[link->a];
            RVec3* pb = &pos[link->b];
            f32 wb = particle_masses[link->b];
            f32 wa = particle_masses[link->a];
            if (!free[link->a]) {
                wb = 0.01f;
            }
            if (!free[link->b]) {
                wa = 0.01f;
            }
            MulVecM(&axis, &link->d, &link->g->rot);
            SubVec(&d, pb, pa);
            f32 dot = PSVECDotProduct(&axis, &d);
            ScaleVector(&proj, axis, dot);
            f32 len = PSVECMag(&proj);
            f32 den = len * (wb + wa);
            den = MaxF(den, 0.0001f);
            f32 k = link->c * len / den;
            AddScaledVec3(pa, *pa, proj, wb * k);
            AddScaledVec3(pb, *pb, proj, -wa * k);
        }
        // Enforce stick distance constraints weighted by inverse particle masses.
        for (i = 0; i < nStick; i++) {
            PStick* st = &sticks[i];
            RVec3* pa = &pos[st->a];
            RVec3* pb = &pos[st->b];
            f32 wb = particle_masses[st->b];
            f32 wa = particle_masses[st->a];
            if (!free[st->a]) {
                wb = 0.01f;
            }
            if (!free[st->b]) {
                wa = 0.01f;
            }
            SubVec(&d2, pb, pa);
            f32 len = PSVECMag(&d2);
            f32 den = len * (wb + wa);
            den = MaxF(den, 0.0001f);
            f32 k = st->stiff * (len - st->rest) / den;
            if (!st->slack || k > 0.0f) {
                AddScaledVec3(pa, *pa, d2, wb * k);
                AddScaledVec3(pb, *pb, d2, -wa * k);
            }
        }
        // Push particles out of the ground plane and damp tangential sliding motion.
        for (i = 0; i < nPart; i++) {
            RVec3* p = &pos[i];
            SubVec(&v, p, &old[i]);
            SubVec(&r, p, &org);
            f32 h = PSVECDotProduct(&r, &up) - collision_radii[i];
            if (h < 0.0f) {
                AddScaledVec3(p, *p, up, -h);
                AddScaledVec3(&v, v, up, -PSVECDotProduct(&up, &v));
                f32 vv = PSVECDotProduct(&v, &v);
                if (vv > 0.00001f * 0.00001f) {
                    f32 f = (0.1f * 0.05f) / (f32)sqrt(vv);
                    f = MinF(1.0f, f);
                    AddScaledVec3(p, *p, v, -f);
                } else {
                    SubVec(p, p, &v);
                }
            }
        }
    }
}

// Integrates the particles, relaxes constraints and restores each particle's acceleration to gravity.
void PSys::Step(void) {
    Integrate();
    RelaxConstraints();
    ResetAccel();
}

// Empty race setup hook. Each particle system allocates its own storage when constructed.
void PSysBegin(void) {}

// Empty race shutdown hook. Individual owners release their particle systems separately.
void PSysEnd(void) {}

// Creates a particle system with the requested particle, stick and anchor capacities and no link capacity.
PSysObj* CreatePSysObj(int nPart, int nStick, int nAnchor) {
    return new ("ppsys") PSysObj(nPart, nStick, nAnchor, 0);
}

// Creates a particle system sized by the description's vertex, edge, pin and link counts.
PSysObj* CreatePSysObjFromDesc(const PSysDesc* desc) {
    return new ("ppsys") PSysObj(desc->nVerts, desc->nEdges, desc->nPins, desc->nLinks);
}

// Deletes one particle system object, releasing its particle and constraint storage through the base destructor.
void DeletePSysObj(PSysObj* sys) { delete sys; }

// SetupPanel uses this to add particles, connect edges and pin vertices to matrices.
// An edge with near-zero stiffness gets a stiffness of 1.
void PSys::Init(int vertex_count, const PanelVert* vertices, int edge_count, const PEdgeDesc* edges, int pin_count,
                const PPinDesc* pins) {
    int i;
    nPart = 0;
    nStick = 0;
    nAnchor = 0;
    nLink = 0;
    for (i = 0; i < vertex_count; i++, vertices++) {
        AddPart(this, &vertices->pos, vertices->mass, vertices->collision_radius);
    }
    for (i = 0; i < edge_count; i++) {
        f32 stiff = edges[i].stiff;
        if (FAbs(stiff) <= FLT_EPSILON) {
            stiff = 1.0f;
        }
        AddStick(this, edges[i].a, edges[i].b, edges[i].extra, stiff);
    }
    for (i = 0; i < pin_count; i++, pins++) {
        if (pins->at) {
            const ValMatrix* matrix = pins->mtx;
            AddAnchorAt(this, pins->idx, matrix, pins->at);
        } else {
            const s32 index = pins->idx;
            const ValMatrix* matrix = pins->mtx;
            const RVec3* point = &pos[index];
            AddAnchorAt(this, index, matrix, point);
        }
    }
}

// Refills the system from a PSysDesc with owner as the frame (a ValMatrix): a particle per vertex at its position
// moved by owner, a stick per edge (stiff as given), each pin anchored to owner at its point, each link set on owner.
void PSys::InitFromDesc(const PSysDesc* desc, const void* owner) {
    int i;
    nPart = 0;
    nStick = 0;
    nAnchor = 0;
    nLink = 0;
    for (i = 0; i < desc->nVerts; i++) {
        const PanelVert* vertex = &desc->verts[i];
        const ValMatrix* m = (const ValMatrix*)owner;
        RVec3 p;
        TransformPointByMtx(&p, vertex->pos, m);
        AddPart(this, &p, vertex->mass, vertex->collision_radius);
    }
    for (i = 0; i < desc->nEdges; i++) {
        const PEdgeDesc* edge = &desc->edges[i];
        AddStick(this, edge->a, edge->b, edge->extra, edge->stiff);
    }
    for (i = 0; i < desc->nPins; i++) {
        AddAnchor(this, desc->pins[i].idx, (const ValMatrix*)owner, desc->pins[i].at);
    }
    for (i = 0; i < desc->nLinks; i++) {
        const PLink* link = &desc->links[i];
        AddLink(this, link->a, link->b, link->c, &link->d, (const ValMatrix*)owner);
    }
}

// Gives every particle the velocity of a body moving with 'vel' and spinning with 'avel' about 'at'.
static inline void SetBodyVelocity(PSys* sys, const RVec3* vel, const RVec3* center, const RVec3* avel) {
    for (int i = 0; i < sys->nPart; i++) {
        RVec3 r;
        RVec3 v;
        SubVec(&r, &sys->pos[i], center);
        PSVECCrossProduct(avel, &r, &v);
        AddTo(&v, vel);
        AddScaledVec3(&sys->old[i], sys->pos[i], v, -(1.0f / 60.0f));
    }
}

// Sets each panel particle's previous position from linear velocity and rotation about the center.
void SetPanelVelocity(PSys* sys, const RVec3* vel, const RVec3* center, const RVec3* avel) {
    SetBodyVelocity(sys, vel, center, avel);
}

// Adds the same acceleration vector to every particle's current acceleration.
static inline void ApplyAcceleration(PSys* sys, const RVec3* acceleration) {
    for (int i = 0; i < sys->nPart; i++) {
        AddTo(&sys->acc[i], acceleration);
    }
}

// Step the points and copy out their positions and count for the driver model and loose panels.
// The unused fence rope code would request positions here too.
void PSys::StepAndGetPoints(RVec3* out, s32* point_count, const RVec3& ground_org, const RVec3& ground_up,
                            const RVec3& push, const RVec3&) {
    org = ground_org;
    up = ground_up;
    RVec3 acceleration;
    ScaleVector(&acceleration, push, 1.0f / Lb(200.0f));
    ApplyAcceleration(this, &acceleration);
    Step();
    s32 k = Count();
    for (int j = 0; j < nPart; j++) {
        CopyVec(out, &Pos(j));
        out++;
    }
    *point_count = k;
}

// Divides the push by Lb(200) and adds the resulting acceleration to each particle before Step.
void PSys::StepWithForce(const RVec3& ground_org, const RVec3& ground_up, const RVec3& push, const RVec3&) {
    org = ground_org;
    up = ground_up;
    RVec3 acceleration;
    ScaleVector(&acceleration, push, 1.0f / Lb(200.0f));
    ApplyAcceleration(this, &acceleration);
    Step();
}

// Push free points toward box faces in the range from first up to but excluding last. A negative end means all
// remaining points. Expand each half extent by the point radius plus ten inches. Test points strictly inside.
// Advance the old position by one sixtieth of the box velocity. Snap each axis to the current side's face
// if the adjusted old position was outside or less than 5 cm inside on that axis. Y and Z include exactly 5 cm.
// With no qualifying axis the point stays inside. The optional centre averages the resulting positions,
// weighting each by squared movement with a minimum weight of 0.00001. The optional push sums each correction
// in reverse multiplied by that point's mass and 1000. Box spin has no effect.
static inline void BoxPush(PSys* sys, const ValMatrix* box_frame, const RVec3& half, const RVec3& vel, int first,
                           int last, RVec3* center, RVec3* push) {
    if (last < 0) {
        last = sys->nPart;
    }
    RVec3 sum(0.0f, 0.0f, 0.0f);
    RVec3 force(0.0f, 0.0f, 0.0f);
    f32 total = 0.0f;
    for (int i = first; i < last; i++) {
        if (sys->free[i] == 0) {
            continue;
        }
        f32 radius = sys->collision_radii[i];
        f32 ex = In(10.0f) + (half.x + radius);
        f32 ey = In(10.0f) + (half.y + radius);
        f32 ez = In(10.0f) + (half.z + radius);
        RVec3 was = sys->pos[i];
        RVec3 p;
        InverseTransformPoint(&p, was, box_frame);
        RVec3 q;
        RVec3 prev;
        RVec3 v = vel;
        AddScaledVec3(&prev, sys->old[i], v, 1.0f / 60.0f);
        InverseTransformPoint(&q, prev, box_frame);
        if (AbsFloat(p.x) < ex && AbsFloat(p.y) < ey && AbsFloat(p.z) < ez) {
            if (AbsFloat(q.x) > -0.05f + ex) {
                p.x = p.x >= 0.0f ? ex : -ex;
            }
            if (AbsFloat(q.y) >= -0.05f + ey) {
                if (p.y > 0.0f) {
                    p.y = ey;
                } else {
                    p.y = -ey;
                }
            }
            if (AbsFloat(q.z) >= -0.05f + ez) {
                if (p.z > 0.0f) {
                    p.z = ez;
                } else {
                    p.z = -ez;
                }
            }
            TransformPointByMtx(&sys->pos[i], p, box_frame);
            RVec3 d;
            SubtractVec3(&d, was, sys->pos[i]);
            f32 k = MaxF(GetVec3SquaredLength(d), 0.00001f);
            AddScaledVec3(&force, force, d, 1000.0f * sys->particle_masses[i]);
            AddScaledVec3(&sum, sum, sys->pos[i], k);
            total += k;
        }
    }
    if (center) {
        ScaleVector(center, sum, 1.0f / MaxF(total, 0.000001f));
    }
    if (push) {
        *push = force;
    }
}

// Passes the particle range, box velocity and optional center and push outputs to BoxPush. Ignores spin.
void PSys::PushFromBox(const ValMatrix* box_frame, const RVec3& half, const RVec3& vel, const RVec3& spin, int first,
                       int last, RVec3* center, RVec3* push) {
    BoxPush(this, box_frame, half, vel, first, last, center, push);
}

// Returns the particle count and pointers to the current and previous position arrays.
void PSys::GetParticles(s32* part_count, RVec3** out_pos, RVec3** out_old) {
    *part_count = nPart;
    *out_pos = pos;
    *out_old = old;
}

// Debug draw: each stick as a line between its two particles, carried into the frame m.
void PSys::DrawSticks(const ValMatrix* draw_frame) {
    u32 col;
    int n = nStick;
    int i = 0;
    if (n > 0) {
        col = kRed;
        for (; i < n; i++) {
            PStick* st = &sticks[i];
            int ia = st->a;
            int ib = st->b;
            RVec3 a = pos[ia];
            RVec3 b = pos[ib];
            RVec3 wa;
            RVec3 wb;
            TransformPointByMtx(&wa, a, draw_frame);
            TransformPointByMtx(&wb, b, draw_frame);
            DrawLineSegment(&wa, &wb, col, 0.04f);
        }
    }
}
