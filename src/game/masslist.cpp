// Working data for the truck physics solver. The car module reserves eight slots.
// 1. Each truck gets a body, wheel contacts, solver settings, ground information and a flag that
//    blocks copying back the solver result. Applying the truck setup clears the flag and fills in
//    mass, inertia, wheel locations, suspension, brakes and drive split.
// 2. Placement resets the solver pose and contacts. It takes the component of the truck's velocity
//    along its Z axis. Each solver wheel starts spinning at that speed divided by its own radius.
// 3. StepCarBodies supplies motion and forces. PostUpdateAllCars solves for each truck on a copy.
//    After more than two seconds nearly stopped with little throttle and heavy braking, carbody
//    holds the flag on while that lasts. The solver still runs. With or without the flag, check the stored position
//    and sample the ground for all four wheels. A failed query gives an upward normal at height -100.
// MassListPostStep runs but does nothing. The car module frees the lists on shutdown.
// Talks to: carbody drives the updates, carsetup supplies defaults, cardyn integrates the motion,
// ground supplies wheel contacts and sphcoll blends in contacts from collisions.
#include "game/mem.h"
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

#include "game/gvec4.h"
#include "game/mvec4.h"
#include "game/masslist.h"
#include "game/vec3_inl.h"

// These uncalled, reconstructed functions retain 0.0f and 1.0f before -1.0f in this unit's constant order.
// That order does not prove original functions, their bodies or their source placement.
static f32 MassListZero(void) { return 0.0f; }
// Unused: this reconstructed helper would supply 1.0 to keep the constants in order. Nothing calls it.
static f32 MassListOne(void) { return 1.0f; }
// The sign that mirrors an offset to the other side of the car.
static const f32 kMassListMinusOne = -1;

s32 gMassListUsed;
s32 gMassListCarCount;           // cars
MassSet* gMassLists;      // per car
ContactSet* gContactSetLists;   // per car
CrossSet* gCrossContactLists;     // per car
u8* gMassListFlags;           // per-car flags
CxEntry* gCxLists;      // per car
u8 lbl_8055E7A8;  // written, never read
MVec4 gMassListWork[0x100];

#include "game/carsetup.h"
#include "game/mathutil.h"
#include "game/cardyn.h"

s32 gMassListUpdatingCar = -1;


// Checks that x, y and z are each between -100000 and 100000 inclusive.
int IsPositionSane(const ValVec3* position) {
    return position->x >= -100000.0f && position->x <= 100000.0f && position->y >= -100000.0f &&
        position->y <= 100000.0f && position->z >= -100000.0f && position->z <= 100000.0f;
}

// Allocates the per-car mass, contact, cross-contact, cx and flag lists for n cars, none added (InitCarBodyModule: 8).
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

// Leaves cross-contact storage alone at allocation. AddMassListCar zeroes the set for each car it adds.
CrossSet::CrossSet(void) {}

// Leaves contact storage alone until AddMassListCar clears it and sets the control, brake and wheel speed vectors.
ContactSet::ContactSet(void) {}

// Leaves mass storage alone until AddMassListCar clears it and sets the initial pose and motion.
MassSet::MassSet(void) {}

// Deletes the five per-car lists AllocMassLists made and zeroes the counts (ShutdownCarBodyModule, ShutdownMinWorld).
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

// Adds a slot with the default setup, upright at Y = 2 with zero linear speed and a small Z spin (0.0001).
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

// Clears the setup and fills the default vehicle physics values before they are applied to a car.
void InitCarPhysicsParams(CarSetup* out) { InitializeVehiclePhysicsParams(out); }

#define DEG(d) ((d) * 3.141592653589793 / 180.0)

// Applies a car setup to car `car`: mass/inertia (and reciprocals) and the integrator's parameter rows - wheel anchors,
// suspension lanes per wheel, a two-point linear tyre force fit, toe angles, brake split, drive split.
void ApplyCarSetupToPhysics(int car, const CarSetup* setup) {
    MVec4 mass(setup->mx, setup->my, setup->mz, setup->mass);
    MVec4 inv(1.0f / setup->mx, 1.0f / setup->my, 1.0f / setup->mz, 1.0f / setup->mass);
    CrossSet* x = &gCrossContactLists[car];
    MassSet* m = &gMassLists[car];
    int i;
    gMassListFlags[car] = 0;
    m->mass = mass;
    m->invMass = inv;
    // Inverse wheel inertia: 2/5 m r^2 for a 50 lb wheel of radius 2.5 ft.
    f32 k5 = 1.0f / (0.4f * Lb(50.0f) * Ft(2.5f) * Ft(2.5f));
    x->inverse_wheel_mass = MVec4(1.0f / Lb(50.0f), 1.0f / Lb(50.0f), 1.0f / Lb(50.0f), 1.0f / Lb(50.0f));
    x->inverse_wheel_inertia = MVec4(k5, k5, k5, k5);
    for (i = 0; i < 4; i++) {
        x->wheel_anchors[i] =
            MVec4(In(30.0f) * ((i & 1) ? 1.0f : kMassListMinusOne), -In(5.0f) - ((i & 1) ? 0.0f : 0.0f),
                  In(54.0f) * ((i & 2) ? kMassListMinusOne : 1.0f));
    }
    f32 lock = sin(setup->wheelLock);
    x->steering_limits = MVec4(lock, lock, 0.0f, 0.0f);
    f32 a = DEG(-0.1);
    f32 b = DEG(0.1);
    x->toe_offsets = MVec4(a, -a, b, -b);
    x->camber_angles = MVec4(0.0f, 0.0f, 0.0f, 0.0f);
    x->drive_split = MVec4(0.0f, 0.0f, 0.5f, 0.5f);
    f32 drag = 0.5f * setup->airDrag * 1.29f;
    x->drag_and_height = MVec4(drag, 0.0f, 0.0f, setup->collideCmHeight - setup->cmHeight);
    x->brake_torque =
        MVec4(setup->brake * setup->front_brake_bias, setup->brake * setup->front_brake_bias,
              setup->brake * (1.0f - setup->front_brake_bias), setup->brake * (1.0f - setup->front_brake_bias));
    // Fit linear load-to-grip and load-to-slip curves between 800 lbf and 2000 lbf.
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
    x->tyre_force_fit = MVec4(c0, ka, b0 - kb * x0, kb);
    x->base_tyre_force_fit = x->tyre_force_fit;
    // Compute resting wheel anchor positions from weight balance, track width, and static sag.
    for (i = 0; i < 4; i++) {
        const WheelSetup* w = &setup->wheels[i];
        int front = !(i & 2);
        int left = !(i & 1);
        f32 share = front ? setup->balance : 1.0f - setup->balance;
        f32 load = kGravity * (0.5f * share * setup->mass);
        f32 t = front ? setup->ftrack : setup->rtrack;
        f32 px = 0.5f * t * (left ? kMassListMinusOne : 1.0f);
        x->wheel_anchors[i] = MVec4(
            px, w->radius - w->rideHeight - setup->collideCmHeight - load / w->spring - load / w->contact_stiffness,
            (1.0f - share) * setup->wheelbase * (front ? 1.0f : kMassListMinusOne));
    }
    x->spring_rates =
        MVec4(setup->wheels[0].spring, setup->wheels[1].spring, setup->wheels[2].spring, setup->wheels[3].spring);
    x->bump_damping = MVec4(setup->wheels[0].bump, setup->wheels[1].bump, setup->wheels[2].bump, setup->wheels[3].bump);
    x->rebound_damping =
        MVec4(setup->wheels[0].rebound, setup->wheels[1].rebound, setup->wheels[2].rebound, setup->wheels[3].rebound);
    x->sway_rates = MVec4(setup->fsway, 0.0f, setup->rsway, 0.0f);
    x->bump_stop_heights = MVec4(setup->wheels[0].bumpstopHeight, setup->wheels[1].bumpstopHeight,
                                 setup->wheels[2].bumpstopHeight, setup->wheels[3].bumpstopHeight);
    x->bump_stop_rates = MVec4(setup->wheels[0].bumpstopRate, setup->wheels[1].bumpstopRate,
                               setup->wheels[2].bumpstopRate, setup->wheels[3].bumpstopRate);
    x->contact_stiffness = MVec4(setup->wheels[0].contact_stiffness, setup->wheels[1].contact_stiffness,
                                 setup->wheels[2].contact_stiffness, setup->wheels[3].contact_stiffness);
    x->contact_damping = MVec4(setup->wheels[0].contact_damping, setup->wheels[1].contact_damping,
                               setup->wheels[2].contact_damping, setup->wheels[3].contact_damping);
    x->wheel_radii =
        MVec4(setup->wheels[0].radius, setup->wheels[1].radius, setup->wheels[2].radius, setup->wheels[3].radius);
    x->drive_split = MVec4(0.5f * (1.0f - setup->torqueBalance), 0.5f * (1.0f - setup->torqueBalance),
                           0.5f * setup->torqueBalance, 0.5f * setup->torqueBalance);
    x->rear_coupling = MVec4(1.29607821f, 0.0f, 0.0f, 0.216013029f);
}

// Unused: would hand the physics solver a network truck's position, rotation, velocity and spin after a
// timeout or a motion prediction, storing the rotation as the conjugate of the quaternion made from the
// truck's axes. No race puts a network truck on the course.
void SetMassListMotion(int car, const ValMatrix* mtx, const ValVec3* vel, const ValVec3* avel) {
    MassSet* s = &gMassLists[car];
    MVec4 q;
    s->pos = MassVec(mtx->pos.x, mtx->pos.y, mtx->pos.z);
    MtxToQuat(mtx->rot, &q);
    s->quat = MVec4(-q.x, -q.y, -q.z, q.w);
    s->vel = MassVec(vel->x, vel->y, vel->z);
    s->angular_velocity = MassVec(avel->x, avel->y, avel->z);
}

// Places the body at the supplied frame with forward_speed along its Z axis. Clears body spin,
// starts wheel speeds from the radii and resets contacts and suspension travel.
void ResetMassListCar(int car, const ValMatrix* mtx, f32 forward_speed) {
    MassSet* s = &gMassLists[car];
    ContactSet* c = &gContactSetLists[car];
    CxEntry* e = &gCxLists[car];
    CrossSet* x = &gCrossContactLists[car];
    MVec4 q;
    s->pos = MassVec(mtx->pos.x, mtx->pos.y, mtx->pos.z);
    MtxToQuat(mtx->rot, &q);
    s->quat = MVec4(-q.x, -q.y, -q.z, q.w);
    s->rot[0] = mtx->rot.x;
    s->rot[1] = mtx->rot.y;
    s->rot[2] = mtx->rot.z;
    s->torque_accumulator = MassVec(0.0f, 0.0f, 0.0f);
    s->force_accumulator = MassVec(0.0f, 0.0f, 0.0f);
    ValVec3 v;
    ScaleVector(&v, mtx->rot.z, forward_speed);
    s->vel = v;
    s->angular_velocity = MassVec(0.0f, 0.0f, 0.0f);
    GVec4 k(x->wheel_radii);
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
        in.Set(x->wheel_anchors[i].x, x->wheel_anchors[i].y, x->wheel_anchors[i].z);
        ValVec3 out;
        MulVecM(&out, &in, &mtx->rot);
        AddVec3(&out, out, mtx->pos);
        c->wheel[i] = out;
    }
    memset(e, 0, sizeof(CxEntry));
    ResetGroundHint(e->hint);
    lbl_8055E7A8 = 1;
}

// Copies the selected car's stored world position for wheel i into the output vector.
void GetMassListWheelPos(int car, int i, ValVec3* out) {
    const ValVec3* p = &gContactSetLists[car].wheel[i];
    out->Set(p->x, p->y, p->z);
}

// Gives the caller the car's contact set, including wheel ground points and normals, without copying it.
void GetCarContactSet(int car, ContactSet** out) { *out = &gContactSetLists[car]; }

// Returns a pointer to the car's cross-contact data, including wheel anchors and mutable wheel radii.
void GetMassListCx(int car, CrossSet** out) { *out = &gCrossContactLists[car]; }

// Post-update contact blending and solver passes.

// Blends the anchor and normal toward the new contact as its plane rises through the old plane.
// For parallel normals, replacement is complete 0.2 above the old plane and zero 0.2 below it.
void BlendCarContact(int car, int i, const RVec3* pt, const RVec3* n) {
    ContactSet* cs = &gContactSetLists[car];
    RVec3 p(cs->wheel[i].x, cs->wheel[i].y, cs->wheel[i].z);
    const MassVec& anchor = cs->ref[i];
    RVec3 ref(anchor.x, anchor.y, anchor.z);
    const ValVec3& normal = cs->nrm[i];
    RVec3 nrm(normal.x, normal.y, normal.z);
    RVec3 d;
    SubtractVec3(&d, p, ref);
    f32 base = PSVECDotProduct(&d, &nrm);
    RVec3 e;
    SubtractVec3(&e, p, *pt);
    f32 pen = PSVECDotProduct(&e, n) - base;
    if (pen > 0.2f || PSVECDotProduct(n, &nrm) < -0.2f) {
        return;
    }
    f32 k = 2.5f * (0.2f + pen);
    k = Clamp(k, 0.0f, 1.0f);
    RVec3 nn(Lerp(n->x, nrm.x, k), Lerp(n->y, nrm.y, k), Lerp(n->z, nrm.z, k));
    nrm = nn;
    PSVECNormalize(&nrm, &nrm);
    RVec3 r(Lerp(pt->x, ref.x, k), Lerp(pt->y, ref.y, k), Lerp(pt->z, ref.z, k));
    ref = r;
    cs->ref[i] = MassVec(ref.x, ref.y, ref.z);
    cs->nrm[i] = nrm;
}

// Supplies the mass, contact, cross contact and Cx arrays and the number of entries in use.
void GetMassListArrays(MassSet** m, ContactSet** cs, CrossSet** cc, CxEntry** cx, s32* n) {
    *m = gMassLists;
    *cs = gContactSetLists;
    *cc = gCrossContactLists;
    *cx = gCxLists;
    *n = gMassListUsed;
}

// Supplies CarPostUpdate with an upward normal and height -100 when the ground query fails.
static inline void GetGroundPointOrDefault(ValVec3* point, ValVec3* normal, s16* ground_hint, s32* surface) {
    if (!GetGroundAt(ground_hint, point, normal, surface)) {
        normal->x = 0.0f;
        normal->y = 1.0f;
        normal->z = 0.0f;
        point->y = -100.0f;
    }
}

// Copies just X, Y and Z for the position, up vector and wheel points in CarPostUpdate.
static inline void CopyMassVectorXYZ(ValVec3* out, const ValVec3* in) { out->Set(in->x, in->y, in->z); }

// Integrate a copy of the body, contacts and settings. Keep the new body and contacts unless the
// truck's stuck flag blocks the copy. If any stored position component falls outside [-100000, 100000]
// or is unordered, move to (0, 100, 0), reset the quaternion and clear body motion, wheel angles,
// wheel speeds and suspension travel and speed. Sample the ground at the stored wheel positions either way.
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
        cs->suspension_travel = cs->wheel_angles = cs->suspension_velocity = cs->wheel_angular_speeds =
            MVec4(0.0f, 0.0f, 0.0f, 0.0f);
        CopyMassVectorXYZ(&p, &m->pos);
    }
    RVec3 up;
    CopyMassVectorXYZ(&up, &m->rot[2]);
    for (i = 0; i < 4; i++) {
        RVec3 pt;
        CopyMassVectorXYZ(&pt, &cs->wheel[i]);
        surface = 0xFF;
        RVec3 n(0.0f, 1.0f, 0.0f);
        GetGroundPointOrDefault(&pt, &n, cx->hint, &surface);
        cx->surface[i] = surface;
        cs->nrm[i] = MVec4(n.x, n.y, n.z, pt.y);
        cs->ref[i] = MassVec(pt.x, pt.y, pt.z);
    }
}

// Runs dynamics for every used car. Flagged cars skip the solver result but still refresh wheel contacts.
void PostUpdateAllCars(void) {
    for (int car = 0; car < gMassListUsed; car++) {
        CarPostUpdate(car);
    }
}

// Runs but does nothing. PostUpdateAllCars already ran the solver.
void MassListPostStep(void) {}

// Stores the car's stuck flag. A nonzero value suppresses mass and contact copyback after integration.
void SetMassListFlag(int car, u8 on) { gMassListFlags[car] = on; }
