// Car mass lists (0x801BD628-0x801BF214): per-car point-mass tables ("masslist") and the contact lists
// built from them each frame ("cslist", "cclist", "cxlist", "alist"), plus a 256-entry scratch table of
// 4-float records. Names are guesses apart
// from the strings.
// The contact lists feed the rigid-body integrator each tick.
// Talks to: carbody (StepCarBodies), carsetup, ground, unk_801BD620 (integrator).
#include "game/quat.h"
#include <string.h>

#include "game/vecmul.h"
#include "game/common.h"
#include "game/ground.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/wheelsetup.h"
#include "game/rvec.h"
#include "game/units.h"
#include <revolution/MTX/vec.h>
#include <math.h>


#include "game/mvec4.h"

// Scalar accessor names and original operation/storage boundaries unproven.
// These values are consumed by the existing vector and arithmetic expressions.
extern const f32 kMassListMinusOne;
// Nothing calls these two: they only keep 0.0f and 1.0f in their place in the data. Names unproven.
static f32 MassListZero(void) { return 0.0f; }
static f32 MassListOne(void) { return 1.0f; }
static inline const f32& MassListMinusOne(void) { return kMassListMinusOne; }
const f32 kMassListMinusOne = -1.0f;

// Game-side view of an MVec4 solver record. Unlike GVec4, Set takes the weight as FloatVal;
// substituting GVec4 changes ResetMassListCar. Name unproven.
struct MLVec4 {
    MLVec4(MVec4 s) {
        Set(RVec3(s.x, s.y, s.z), s.W());
    }
    void Set(const RVec3& p, FloatVal w_) {
        x = p.x;
        y = p.y;
        z = p.z;
        w = w_;
    }
    f32 x, y, z, w;
};

// A 3-vector in a 4-float slot (w unset). Retail has its copy function besides an identical one for MVec4. Name unproven.
struct MassVec : MVec4 {
    MassVec(void) {}
    MassVec(f32 x_, f32 y_, f32 z_) {
        x = x_;
        y = y_;
        z = z_;
    }
    MassVec& operator=(const ValVec3& v) {
        *this = MassVec(v.x, v.y, v.z);
        return *this;
    }
};

struct MassSet {
    MassSet(void);
    MassVec pos;    // offset 0x0
    MassVec rot[3]; // offset 0x10 (rows)
    MVec4 quat;     // offset 0x40
    MassVec vel;    // offset 0x50
    MassVec angular_velocity;    // offset 0x60
    MVec4 mass;     // offset 0x70 (inertia x, y, z, mass)
    MVec4 invMass;  // offset 0x80 (reciprocals)
    MassVec force_accumulator;    // offset 0x90
    MassVec torque_accumulator;    // offset 0xA0
};

struct ContactSet {
    ContactSet(void);
    MVec4 suspension_travel;             // offset 0x0
    MVec4 wheel_angles;            // offset 0x10
    MVec4 suspension_velocity;            // offset 0x20
    MVec4 wheel_angular_speeds;            // offset 0x30
    MassVec wheel[4];     // offset 0x40, wheel points
    MVec4 engine_state;            // offset 0x80
    MVec4 wheel_slip_state[4];         // offset 0x90
    MassVec wheel_contact_forces[4];       // offset 0xD0
    MVec4 nrm[4];         // offset 0x110, per-wheel contact plane normal
    MassVec ref[4];       // offset 0x150, per-wheel contact plane anchor
    MVec4 controls;           // offset 0x190
    MVec4 wheel_brake_inputs;           // offset 0x1A0
    u8 pad1B0[0x40];
};

struct CrossSet {
    CrossSet(void);
    MVec4 row[25];   // offset 0x0, the integrator's per-car parameter rows (IntegrateCarDynamics t[]): 0-3 wheel anchors
                     // (body space), 7-9 and 12-17 per-wheel suspension lanes, 10-11 tyre force fit, ...
};

struct CxEntry {
    s16 hint[2];
    s32 surface[4];  // offset 0x4, per wheel
};

s32 gMassListUsed;
s32 gMassListCarCount;           // cars
MassSet* gMassLists;      // per car
ContactSet* gContactSetLists;   // per car
CrossSet* gCrossContactLists;     // per car
u8* gMassListFlags;           // per-car flags
CxEntry* gCxLists;      // per car
u8 lbl_8055E7A8;
MVec4 gMassListWork[0x100];

#include "game/carsetup.h"
#include "game/mathutil.h"

extern "C" {
void InitCarPhysicsParams(CarSetup* out);
void ApplyCarSetupToPhysics(int car, const CarSetup* setup);
int GetGroundAt(void* h, ValVec3* p, ValVec3* n, s32* surface);
void InitializeVehiclePhysicsParams(CarSetup* out);
void IntegrateCarDynamics(void* t, s16 a, s16 b, s16 c);
s32 gMassListUpdatingCar = -1;
}

void* operator new[](size_t size, const char* name);
void operator delete[](void* p);


extern "C" {

int IsPositionSane(const ValVec3* position) {
    int r = 0;
    if (position->x >= -100000.0f && position->x <= 100000.0f && position->y >= -100000.0f && position->y <= 100000.0f &&
        position->z >= -100000.0f && position->z <= 100000.0f) {
        r = 1;
    }
    return r;
}

void AllocMassLists(int n) {
    gMassListCarCount = n;
    gMassListUsed = 0;
    gMassLists = new ("masslist") MassSet[n];
    gContactSetLists = new ("cslist") ContactSet[gMassListCarCount];
    gCrossContactLists = new ("cclist") CrossSet[gMassListCarCount];
    gCxLists = new ("cxlist") CxEntry[gMassListCarCount];
    gMassListFlags = new ("alist") u8[gMassListCarCount];
    lbl_8055E7A8 = 1;
}

}  // extern "C"

CrossSet::CrossSet(void) {}

ContactSet::ContactSet(void) {}

MassSet::MassSet(void) {}

extern "C" {

void FreeMassList(void) {
    delete[] gMassLists;
    delete[] gContactSetLists;
    delete[] gCrossContactLists;
    delete[] gCxLists;
    delete[] gMassListFlags;
    gMassLists = 0;
    gMassListUsed = 0;
    gMassListCarCount = 0;
}

// Adds a car: clears its records and starts it at rest, upright, 2 units up.
void AddMassListCar(void) {
    CarSetup out;
    int car = gMassListUsed++;
    MassSet* m = &gMassLists[car];
    ContactSet* c = &gContactSetLists[car];
    CrossSet* x = &gCrossContactLists[car];
    CxEntry* e = &gCxLists[car];
    memset(m, 0, sizeof(MassSet));
    memset(c, 0, sizeof(ContactSet));
    memset(x, 0, sizeof(CrossSet));
    memset(e, 0, sizeof(CxEntry));
    ResetGroundHint(e->hint);
    m->pos = MassVec(0.0f, 2.0f, 0.0f);
    m->vel = MassVec(0.0f, 0.0f, 0.0f);
    m->angular_velocity = MassVec(0.0f, 0.0f, 0.0001f);
    m->torque_accumulator = MassVec(0.0f, 0.0f, 0.0f);
    f32 angle = 0.0f;
    m->quat = MVec4(0.0f, 0.0f, sin(0.5f * angle), cos(0.5f * angle));
    m->rot[0] = MassVec(1.0f, 0.0f, 0.0f);
    m->rot[1] = MassVec(0.0f, 1.0f, 0.0f);
    m->rot[2] = MassVec(0.0f, 0.0f, 1.0f);
    c->controls = MVec4(0.0f, 0.0f, 0.0f, 0.0f);
    c->wheel_brake_inputs = MVec4(0.0f, 0.0f, 0.0f, 0.0f);
    c->wheel_angular_speeds = MVec4(0.0f, 0.0f, 0.0f, 0.0f);
    InitCarPhysicsParams(&out);
    ApplyCarSetupToPhysics(car, &out);
}

void InitCarPhysicsParams(CarSetup* out) { InitializeVehiclePhysicsParams(out); }

// Applies a car setup to car `car`: mass/inertia (and reciprocals) and the integrator's parameter rows - wheel anchors,
// suspension lanes per wheel, a two-point linear tyre force fit, toe angles, brake split, drive split.
#define DEG(d) ((d) * 3.141592653589793 / 180.0)

void ApplyCarSetupToPhysics(int car, const CarSetup* setup) {
    MVec4 mass(setup->mx, setup->my, setup->mz, setup->mass);
    MVec4 inv(1.0f / setup->mx, 1.0f / setup->my, 1.0f / setup->mz, 1.0f / setup->mass);
    CrossSet* x = &gCrossContactLists[car];
    MassSet* m = &gMassLists[car];
    int i;
    gMassListFlags[car] = 0;
    m->mass = mass;
    m->invMass = inv;
    f32 k5 = 0.189215347f;
    x->row[4] = MVec4(1.0f / Lb(50.0f), 1.0f / Lb(50.0f), 1.0f / Lb(50.0f), 1.0f / Lb(50.0f));
    x->row[5] = MVec4(k5, k5, k5, k5);
    for (i = 0; i < 4; i++) {
        x->row[i] = MVec4(In(30.0f) * ((i & 1) ? 1.0f : MassListMinusOne()), -In(5.0f) - ((i & 1) ? 0.0f : 0.0f),
                          In(54.0f) * ((i & 2) ? MassListMinusOne() : 1.0f));
    }
    f32 lock = sin(setup->wheelLock);
    x->row[18] = MVec4(lock, lock, 0.0f, 0.0f);
    f32 a = DEG(-0.1);
    f32 b = DEG(0.1);
    x->row[19] = MVec4(a, -a, b, -b);
    x->row[20] = MVec4(0.0f, 0.0f, 0.0f, 0.0f);
    x->row[21] = MVec4(0.0f, 0.0f, 0.5f, 0.5f);
    f32 drag = 0.5f * setup->airDrag * 1.29f;
    x->row[6] = MVec4(drag, 0.0f, 0.0f, setup->collideCmHeight - setup->cmHeight);
    x->row[22] = MVec4(setup->brake * setup->front_brake_bias, setup->brake * setup->front_brake_bias, setup->brake * (1.0f - setup->front_brake_bias),
                       setup->brake * (1.0f - setup->front_brake_bias));
    {
        f32 g = 0.9f * setup->grip;
        f32 lf = setup->loadFactor;
        f32 sl = 0.25f * setup->slip;
        f32 x0 = Lbf(800.0f) * lf;
        f32 a0 = 1.46f * g;
        f32 x1 = Lbf(2000.0f) * lf;
        f32 a1 = 1.25f * g;
        f32 ka = (a1 - a0) / (x1 - x0);
        f32 c0 = a0 - ka * x0;
        f32 b0 = 104856.312f * g * sl;
        f32 b1 = 161887.922f * g * sl;
        f32 kb = (b1 - b0) / (x1 - x0);
        x->row[10] = MVec4(c0, ka, b0 - kb * x0, kb);
        x->row[11] = x->row[10];
    }
    for (i = 0; i < 4; i++) {
        const WheelSetup* w = &setup->wheels[i];
        int front = !(i & 2);
        int left = !(i & 1);
        f32 share = front ? setup->balance : 1.0f - setup->balance;
        f32 load = 9.81f * (0.5f * share * setup->mass);
        f32 t = front ? setup->ftrack : setup->rtrack;
        f32 px = 0.5f * t * (left ? MassListMinusOne() : 1.0f);
        x->row[i] = MVec4(px, w->radius - w->rideHeight - setup->collideCmHeight - load / w->spring - load / w->contact_stiffness,
                          (1.0f - share) * setup->wheelbase * (front ? 1.0f : MassListMinusOne()));
    }
    x->row[12] = MVec4(setup->wheels[0].spring, setup->wheels[1].spring, setup->wheels[2].spring, setup->wheels[3].spring);
    x->row[13] = MVec4(setup->wheels[0].bump, setup->wheels[1].bump, setup->wheels[2].bump, setup->wheels[3].bump);
    x->row[14] = MVec4(setup->wheels[0].rebound, setup->wheels[1].rebound, setup->wheels[2].rebound, setup->wheels[3].rebound);
    x->row[15] = MVec4(setup->fsway, 0.0f, setup->rsway, 0.0f);
    x->row[16] = MVec4(setup->wheels[0].bumpstopHeight, setup->wheels[1].bumpstopHeight, setup->wheels[2].bumpstopHeight,
                       setup->wheels[3].bumpstopHeight);
    x->row[17] = MVec4(setup->wheels[0].bumpstopRate, setup->wheels[1].bumpstopRate, setup->wheels[2].bumpstopRate,
                       setup->wheels[3].bumpstopRate);
    x->row[8] = MVec4(setup->wheels[0].contact_stiffness, setup->wheels[1].contact_stiffness, setup->wheels[2].contact_stiffness, setup->wheels[3].contact_stiffness);
    x->row[9] = MVec4(setup->wheels[0].contact_damping, setup->wheels[1].contact_damping, setup->wheels[2].contact_damping, setup->wheels[3].contact_damping);
    x->row[7] = MVec4(setup->wheels[0].radius, setup->wheels[1].radius, setup->wheels[2].radius, setup->wheels[3].radius);
    x->row[21] = MVec4(0.5f * (1.0f - setup->torqueBalance), 0.5f * (1.0f - setup->torqueBalance), 0.5f * setup->torqueBalance,
                       0.5f * setup->torqueBalance);
    x->row[23] = MVec4(1.29607821f, 0.0f, 0.0f, 0.216013029f);
}

// Sets a car's body from a matrix (rows + origin) and its linear/angular velocities: the rotation is
// converted to a quaternion (Shoemake) and stored conjugated.
// Matrix -> quaternion (Shoemake); the same inline helpers as interlude's RotToQuat (a shared header originally).
static inline void MtxToQuat(const ValMatrix* r, MVec4* q) {
    const f32(*m)[3] = (const f32(*)[3])r;
    f32 tr = r->rot.x.x + r->rot.y.y + r->rot.z.z;
    if (tr > 0.0f) {
        f32 s = sqrt(1.0f + tr);
        q->w = 0.5f * s;
        s = 0.5f / s;
        q->x = (m[1][2] - m[2][1]) * s;
        q->y = (m[2][0] - m[0][2]) * s;
        q->z = (m[0][1] - m[1][0]) * s;
    } else {
        MtxToQuatAxis((f32(*)[3])m, q);
    }
}

void SetMassListMotion(int car, const ValMatrix* mtx, const ValVec3* vel, const ValVec3* avel) {
    MassSet* s = &gMassLists[car];
    MVec4 q;
    s->pos = MassVec(mtx->pos.x, mtx->pos.y, mtx->pos.z);
    MtxToQuat(mtx, &q);
    s->quat = MVec4(-q.x, -q.y, -q.z, q.w);
    s->vel = MassVec(vel->x, vel->y, vel->z);
    s->angular_velocity = MassVec(avel->x, avel->y, avel->z);
}

// Resets a car's body to rest at a matrix: position and orientation from it, velocity a along its z axis,
// contact points moved into place.
void ResetMassListCar(int car, const ValMatrix* mtx, f32 forward_speed) {
    MassSet* s = &gMassLists[car];
    ContactSet* c = &gContactSetLists[car];
    CxEntry* e = &gCxLists[car];
    CrossSet* x = &gCrossContactLists[car];
    MVec4 q;
    s->pos = MassVec(mtx->pos.x, mtx->pos.y, mtx->pos.z);
    MtxToQuat(mtx, &q);
    s->quat = MVec4(-q.x, -q.y, -q.z, q.w);
    s->rot[0] = mtx->rot.x;
    s->rot[1] = mtx->rot.y;
    s->rot[2] = mtx->rot.z;
    s->torque_accumulator = MassVec(0.0f, 0.0f, 0.0f);
    s->force_accumulator = MassVec(0.0f, 0.0f, 0.0f);
    ValVec3 v;
    v.x = mtx->rot.z.x * forward_speed;
    v.y = mtx->rot.z.y * forward_speed;
    v.z = mtx->rot.z.z * forward_speed;
    s->vel = v;
    s->angular_velocity = MassVec(0.0f, 0.0f, 0.0f);
    MLVec4 k(x->row[7]);
    f32 ix = forward_speed;
    f32 iy = forward_speed;
    f32 iz = forward_speed;
    f32 iw = forward_speed;
    c->suspension_travel = MVec4(0.0f, 0.0f, 0.0f, 0.0f);
    c->suspension_velocity = MVec4(0.0f, 0.0f, 0.0f, 0.0f);
    c->wheel_angles = MVec4(0.0f, 0.0f, 0.0f, 0.0f);
    ix /= k.x;
    iy /= k.y;
    iz /= k.z;
    iw /= k.w;
    c->wheel_angular_speeds = MVec4(ix, iy, iz, iw);
    c->engine_state = MVec4(0.0f, 0.0f, 0.0f, 0.0f);
    c->controls = MVec4(0.0f, 0.0f, 0.0f, 0.0f);
    c->wheel_brake_inputs = MVec4(0.0f, 0.0f, 0.0f, 0.0f);
    for (int i = 0; i < 4; i++) {
        c->nrm[i] = MVec4(0.0f, 1.0f, 0.0f, -100.0f);
        c->ref[i] = MassVec(0.0f, -100.0f, 0.0f);
        c->wheel_contact_forces[i] = MassVec(0.0f, 0.0f, 0.0f);
        c->wheel_slip_state[i] = MVec4(0.0f, 0.0f, 0.0f, 0.0f);
        ValVec3 in;
        in.Set(x->row[i].x, x->row[i].y, x->row[i].z);
        ValVec3 out;
        MulVecM(&out, &in, &mtx->rot);
        out.x += mtx->pos.x;
        out.y += mtx->pos.y;
        out.z += mtx->pos.z;
        c->wheel[i] = out;
    }
    memset(e, 0, sizeof(CxEntry));
    ResetGroundHint(e->hint);
    lbl_8055E7A8 = 1;
}

void GetMassListWheelPos(int car, int i, ValVec3* out) {
    const ValVec3* p = &gContactSetLists[car].wheel[i];
    out->Set(p->x, p->y, p->z);
}

void GetCarContactSet(int car, ContactSet** out) { *out = &gContactSetLists[car]; }

void GetMassListCx(int car, CrossSet** out) { *out = &gCrossContactLists[car]; }

// Post-update contact blending and solver passes.

// Blends the anchor and normal toward the new contact as its plane rises through the old plane.
// For parallel normals, replacement is complete 0.2 above the old plane and zero 0.2 below it.
}
extern "C" {

void BlendCarContact(int car, int i, const RVec3* pt, const RVec3* n) {
    ContactSet* cs = &gContactSetLists[car];
    RVec3 p(cs->wheel[i].x, cs->wheel[i].y, cs->wheel[i].z);
    const MassVec& anchor = cs->ref[i];
    RVec3 ref(anchor.x, anchor.y, anchor.z);
    const ValVec3& normal = cs->nrm[i];
    RVec3 nrm(normal.x, normal.y, normal.z);
    RVec3 d;
    d.x = p.x - ref.x;
    d.y = p.y - ref.y;
    d.z = p.z - ref.z;
    f32 base = PSVECDotProduct(&d, &nrm);
    RVec3 e;
    e.x = p.x - pt->x;
    e.y = p.y - pt->y;
    e.z = p.z - pt->z;
    f32 pen = PSVECDotProduct(&e, n) - base;
    if (pen > 0.2f || PSVECDotProduct(n, &nrm) < -0.2f) {
        return;
    }
    f32 k = 2.5f * (0.2f + pen);
    k = 1.0f < k ? 1.0f : k;
    k = k > 0.0f ? k : 0.0f;
    RVec3 nn(Lerp(n->x, nrm.x, k), Lerp(n->y, nrm.y, k), Lerp(n->z, nrm.z, k));
    nrm = nn;
    PSVECNormalize(&nrm, &nrm);
    RVec3 r(Lerp(pt->x, ref.x, k), Lerp(pt->y, ref.y, k), Lerp(pt->z, ref.z, k));
    ref = r;
    cs->ref[i] = MassVec(ref.x, ref.y, ref.z);
    cs->nrm[i] = MVec4(nrm.x, nrm.y, nrm.z);
}

void GetMassListArrays(MassSet** m, ContactSet** cs, CrossSet** cc, CxEntry** cx, s32* n) {
    *m = gMassLists;
    *cs = gContactSetLists;
    *cc = gCrossContactLists;
    *cx = gCxLists;
    *n = gMassListUsed;
}

static inline void GetGroundPointOrDefault(ValVec3* point, ValVec3* normal, void* ground_hint, s32* surface) {
    if (!GetGroundAt(ground_hint, point, normal, surface)) {
        normal->x = 0.0f;
        normal->y = 1.0f;
        normal->z = 0.0f;
        point->y = -100.0f;
    }
}

static inline void CopyMassVectorXYZ(ValVec3* out, const ValVec3* in) { out->Set(in->x, in->y, in->z); }

// Car post-update for one car: runs the contact solver on a scratch copy of its tables, keeps the
// result unless the car is frozen, resets it if its mass position went out of range and refreshes the
// per-wheel ground contacts.
static inline void CarPostUpdate(int car) {
    int i;
    s32 surface;
    memcpy(&gMassListWork[0], &gMassLists[car], sizeof(MassSet));
    memcpy(&gMassListWork[0xB], &gContactSetLists[car], sizeof(ContactSet));
    memcpy(&gMassListWork[0x2A], &gCrossContactLists[car], sizeof(CrossSet));
    gMassListUpdatingCar = car;
    IntegrateCarDynamics(gMassListWork, 0, 0xB, 0x2A);
    gMassListUpdatingCar = -1;
    if (!gMassListFlags[car]) {
        memcpy(&gMassLists[car], &gMassListWork[0], sizeof(MassSet));
        memcpy(&gContactSetLists[car], &gMassListWork[0xB], sizeof(ContactSet));
    }
    CxEntry* cx = &gCxLists[car];
    ContactSet* cs = &gContactSetLists[car];
    MassSet* m = &gMassLists[car];
    RVec3 p;
    CopyMassVectorXYZ(&p, &m->pos);
    if (!IsPositionSane(&p)) {
        DebugPrint("CarPostUpdate: illegal mass position (%f %f %f)", p.x, p.y, p.z);
        m->pos = MassVec(0.0f, 100.0f, 0.0f);
        m->quat = MVec4(0.0f, 0.0f, 0.0f, 1.0f);
        m->vel = m->angular_velocity = MassVec(0.0f, 0.0f, 0.0f);
        cs->suspension_travel = cs->wheel_angles = cs->suspension_velocity = cs->wheel_angular_speeds = MVec4(0.0f, 0.0f, 0.0f, 0.0f);
        CopyMassVectorXYZ(&p, &m->pos);
    }
    RVec3 up;
    CopyMassVectorXYZ(&up, &m->rot[2]);
    for (i = 0; i < 4; i++) {
        RVec3 pt;
        CopyMassVectorXYZ(&pt, &cs->wheel[i]);
        surface = 0xFF;
        RVec3 n(0.0f, 1.0f, 0.0f);
        GetGroundPointOrDefault(&pt, &n, cx, &surface);
        cx->surface[i] = surface;
        cs->nrm[i] = MVec4(n.x, n.y, n.z, pt.y);
        cs->ref[i] = MassVec(pt.x, pt.y, pt.z);
    }
}

void PostUpdateAllCars(void) {
    for (int car = 0; car < gMassListUsed; car++) {
        CarPostUpdate(car);
    }
}

void fn_801BF1B4(void) {}

void SetMassListFlag(int car, u8 on) { gMassListFlags[car] = on; }

}  // extern "C"
