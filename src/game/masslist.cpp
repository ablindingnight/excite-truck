// Car mass lists (0x801BD628-0x801BF214): per-car point-mass tables ("masslist") and the contact lists
// built from them each frame ("cslist", "cclist", "cxlist", "alist"), plus a 256-entry scratch table of
// 4-float records. Names are guesses apart
// from the strings.
#include "game/common.h"
#include "game/wheelsetup.h"
#include "game/rvec.h"
#include "game/units.h"
#include <revolution/MTX/vec.h>
#include "game/vec3_init.h"
#include "game/vpos.h"



// MVec3: valvec3.h's ValVec3.
#include "game/mvec4.h"

// Scalar accessor names and original operation/storage boundaries unproven.
// These values are consumed by the existing vector and arithmetic expressions.
extern const f32 kMassListMinusOne;
// Pragma unproven: expand the zero/one value reads automatically. Value returns
// preserve the compiler's handling of conditional float literals; the linker
// discards the optional emitted local copies.
#pragma push
#pragma auto_inline on
static f32 MassListZero(void) { return 0.0f; }
static f32 MassListOne(void) { return 1.0f; }
#pragma pop
static inline const f32& MassListMinusOne(void) { return kMassListMinusOne; }
const f32 kMassListMinusOne = -1.0f;

// MLV3: rvec.h's RVec3.

// The solver-record 4-vector family (carbody CbVec4, minworld MWV4). Names unproven.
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
    MassVec v60;    // offset 0x60
    MVec4 mass;     // offset 0x70 (inertia x, y, z, mass)
    MVec4 invMass;  // offset 0x80 (reciprocals)
    MassVec v90;    // offset 0x90
    MassVec vA0;    // offset 0xA0
};

struct ContactSet {
    ContactSet(void);
    MVec4 v0;             // offset 0x0
    MVec4 v10;            // offset 0x10
    MVec4 v20;            // offset 0x20
    MVec4 v30;            // offset 0x30
    MassVec wheel[4];     // offset 0x40, wheel points
    MVec4 v80;            // offset 0x80
    MVec4 v90[4];         // offset 0x90
    MassVec vD0[4];       // offset 0xD0
    MVec4 nrm[4];         // offset 0x110, per-wheel contact plane normal
    MassVec ref[4];       // offset 0x150, per-wheel contact plane anchor
    MVec4 v190;           // offset 0x190
    MVec4 v1A0;           // offset 0x1A0
    u8 pad1B0[0x40];
};

struct CrossSet {
    CrossSet(void);
    MVec4 row[25];   // offset 0x0, the integrator's per-car parameter rows (fn_801BA088 t[]): 0-3 wheel anchors
                     // (body space), 7-9 and 12-17 per-wheel suspension lanes, 10-11 tyre force fit, ...
};

struct CxEntry {
    u8 data[0x4];
    s32 surface[4];  // offset 0x4, per wheel
};

ModuleTag lbl_8055E780;
u32 lbl_8055E788 = ARGB(0xFF, 0xFF, 0, 0);
s32 lbl_8055E78C;
s32 gMassListCarCount;           // cars
MassSet* gMassLists;      // per car
ContactSet* gContactSetLists;   // per car
CrossSet* gCrossContactLists;     // per car
u8* gMassListFlags;           // per-car flags
CxEntry* gCxLists;      // per car
u8 lbl_8055E7A8;
MVec4 lbl_80436D48[0x100];

#include "game/carsetup.h"
#include "game/mathutil.h"

extern "C" {
void* memset(void* p, int c, size_t n);
double cos(double x);
double sin(double x);
double sqrt(double x);
void ResetGroundHint(CxEntry* e);
void fn_801BDA70(CarSetup* out);
void ApplyCarSetupToPhysics(int car, const CarSetup* out);
int GetGroundAt(void* h, ValVec3* p, ValVec3* n, s32* surface);
void InitializeVehiclePhysicsParams(CarSetup* out);
void* memcpy(void* dst, const void* src, size_t n);
void DebugPrint(const char* fmt, ...);  // debug print
void fn_801BA088(void* t, s16 a, s16 b, s16 c);
s32 lbl_8055A920 = -1;
}

void* operator new[](size_t size, const char* name);
void operator delete[](void* p);



extern "C" {

int IsPositionSane(const ValVec3* v) {
    int r = 0;
    if (v->x >= -100000.0f && v->x <= 100000.0f && v->y >= -100000.0f && v->y <= 100000.0f &&
        v->z >= -100000.0f && v->z <= 100000.0f) {
        r = 1;
    }
    return r;
}

void AllocMassLists(int n) {
    gMassListCarCount = n;
    lbl_8055E78C = 0;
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
    lbl_8055E78C = 0;
    gMassListCarCount = 0;
}

// Adds a car: clears its records and starts it at rest, upright, 2 units up.
void AddMassListCar(void) {
    CarSetup out;
    int car = lbl_8055E78C++;
    MassSet* m = &gMassLists[car];
    ContactSet* c = &gContactSetLists[car];
    CrossSet* x = &gCrossContactLists[car];
    CxEntry* e = &gCxLists[car];
    memset(m, 0, sizeof(MassSet));
    memset(c, 0, sizeof(ContactSet));
    memset(x, 0, sizeof(CrossSet));
    memset(e, 0, sizeof(CxEntry));
    ResetGroundHint(e);
    m->pos = MassVec(MassListZero(), 2.0f, MassListZero());
    m->vel = MassVec(MassListZero(), MassListZero(), MassListZero());
    m->v60 = MassVec(MassListZero(), MassListZero(), 0.0001f);
    m->vA0 = MassVec(MassListZero(), MassListZero(), MassListZero());
    f32 angle = MassListZero();
    m->quat = MVec4(MassListZero(), MassListZero(), sin(0.5f * angle), cos(0.5f * angle));
    m->rot[0] = MassVec(MassListOne(), MassListZero(), MassListZero());
    m->rot[1] = MassVec(MassListZero(), MassListOne(), MassListZero());
    m->rot[2] = MassVec(MassListZero(), MassListZero(), MassListOne());
    c->v190 = MVec4(MassListZero(), MassListZero(), MassListZero(), MassListZero());
    c->v1A0 = MVec4(MassListZero(), MassListZero(), MassListZero(), MassListZero());
    c->v30 = MVec4(MassListZero(), MassListZero(), MassListZero(), MassListZero());
    fn_801BDA70(&out);
    ApplyCarSetupToPhysics(car, &out);
}

void fn_801BDA70(CarSetup* out) { InitializeVehiclePhysicsParams(out); }

// Applies a car setup to car `car`: mass/inertia (and reciprocals) and the integrator's parameter rows - wheel anchors,
// suspension lanes per wheel, a two-point linear tyre force fit, toe angles, brake split, drive split.
#define DEG(d) ((d) * 3.141592653589793 / 180.0)

void ApplyCarSetupToPhysics(int car, const CarSetup* s) {
    MVec4 mass(s->mx, s->my, s->mz, s->mass);
    MVec4 inv(MassListOne() / s->mx, MassListOne() / s->my, MassListOne() / s->mz, MassListOne() / s->mass);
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
        x->row[i] = MVec4(In(30.0f) * ((i & 1) ? MassListOne() : MassListMinusOne()), -In(5.0f) - ((i & 1) ? MassListZero() : MassListZero()),
                          In(54.0f) * ((i & 2) ? MassListMinusOne() : MassListOne()));
    }
    f32 lock = sin(s->wheelLock);
    x->row[18] = MVec4(lock, lock, MassListZero(), MassListZero());
    f32 a = DEG(-0.1);
    f32 b = DEG(0.1);
    x->row[19] = MVec4(a, -a, b, -b);
    x->row[20] = MVec4(MassListZero(), MassListZero(), MassListZero(), MassListZero());
    x->row[21] = MVec4(MassListZero(), MassListZero(), 0.5f, 0.5f);
    f32 drag = 0.5f * s->airDrag * 1.29f;
    x->row[6] = MVec4(drag, MassListZero(), MassListZero(), s->collideCmHeight - s->cmHeight);
    x->row[22] = MVec4(s->brake * s->unk11C, s->brake * s->unk11C, s->brake * (MassListOne() - s->unk11C),
                       s->brake * (MassListOne() - s->unk11C));
    {
        f32 g = 0.9f * s->grip;
        f32 lf = s->loadFactor;
        f32 sl = 0.25f * s->slip;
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
        const WheelSetup* w = &s->wheels[i];
        int front = !(i & 2);
        int left = !(i & 1);
        f32 share = front ? s->balance : MassListOne() - s->balance;
        f32 load = 9.81f * (0.5f * share * s->mass);
        f32 t = front ? s->ftrack : s->rtrack;
        f32 px = 0.5f * t * (left ? MassListMinusOne() : MassListOne());
        x->row[i] = MVec4(px, w->radius - w->rideHeight - s->collideCmHeight - load / w->spring - load / w->unk1C,
                          (1.0f - share) * s->wheelbase * (front ? MassListOne() : MassListMinusOne()));
    }
    x->row[12] = MVec4(s->wheels[0].spring, s->wheels[1].spring, s->wheels[2].spring, s->wheels[3].spring);
    x->row[13] = MVec4(s->wheels[0].bump, s->wheels[1].bump, s->wheels[2].bump, s->wheels[3].bump);
    x->row[14] = MVec4(s->wheels[0].rebound, s->wheels[1].rebound, s->wheels[2].rebound, s->wheels[3].rebound);
    x->row[15] = MVec4(s->fsway, MassListZero(), s->rsway, MassListZero());
    x->row[16] = MVec4(s->wheels[0].bumpstopHeight, s->wheels[1].bumpstopHeight, s->wheels[2].bumpstopHeight,
                       s->wheels[3].bumpstopHeight);
    x->row[17] = MVec4(s->wheels[0].bumpstopRate, s->wheels[1].bumpstopRate, s->wheels[2].bumpstopRate,
                       s->wheels[3].bumpstopRate);
    x->row[8] = MVec4(s->wheels[0].unk1C, s->wheels[1].unk1C, s->wheels[2].unk1C, s->wheels[3].unk1C);
    x->row[9] = MVec4(s->wheels[0].unk20, s->wheels[1].unk20, s->wheels[2].unk20, s->wheels[3].unk20);
    x->row[7] = MVec4(s->wheels[0].radius, s->wheels[1].radius, s->wheels[2].radius, s->wheels[3].radius);
    x->row[21] = MVec4(0.5f * (MassListOne() - s->torqueBalance), 0.5f * (MassListOne() - s->torqueBalance), 0.5f * s->torqueBalance,
                       0.5f * s->torqueBalance);
    x->row[23] = MVec4(1.29607821f, MassListZero(), MassListZero(), 0.216013029f);
}

// Sets a car's body from a matrix (rows + origin) and its linear/angular velocities: the rotation is
// converted to a quaternion (Shoemake) and stored conjugated.
// Matrix -> quaternion (Shoemake); the same inline helpers as interlude's RotToQuat (a shared header originally).
static inline void MtxToQuatAxis(f32 (*m)[3], MVec4* q) {
    f32* v = &q->x;
    int i = 0;
    if (m[1][1] > m[0][0]) {
        i = 1;
    }
    if (m[2][2] > m[i][i]) {
        i = 2;
    }
    int j = (i + 1) % 3;
    int k = (j + 1) % 3;
    f32 s = sqrt(MassListOne() + (m[i][i] - (m[j][j] + m[k][k])));
    v[i] = 0.5f * s;
    s = 0.5f / s;
    q->w = (m[j][k] - m[k][j]) * s;
    v[j] = (m[i][j] + m[j][i]) * s;
    v[k] = (m[i][k] + m[k][i]) * s;
}

static inline void MtxToQuat(const ValMatrix* r, MVec4* q) {
    const f32(*m)[3] = (const f32(*)[3])r;
    f32 tr = r->basis[0].x + r->basis[1].y + r->basis[2].z;
    if (tr > MassListZero()) {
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

void UpdateCarPhysics(int car, const ValMatrix* mtx, const ValVec3* vel, const ValVec3* avel) {
    MassSet* s = &gMassLists[car];
    MVec4 q;
    s->pos = MassVec(mtx->origin.x, mtx->origin.y, mtx->origin.z);
    MtxToQuat(mtx, &q);
    s->quat = MVec4(-q.x, -q.y, -q.z, q.w);
    s->vel = MassVec(vel->x, vel->y, vel->z);
    s->v60 = MassVec(avel->x, avel->y, avel->z);
}

static inline f32 Dot3Rev(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f) { return e * f + (a * b + c * d); }

static inline void MulVec(ValVec3* out, const ValVec3* in, const ValMatrix* m) {
    const f32* r = &m->basis[0].x;
    if (out == in) {
        f32 x = Dot3Rev(in->x, r[0], in->y, r[3], in->z, r[6]);
        f32 y = Dot3Rev(in->x, r[1], in->y, r[4], in->z, r[7]);
        f32 z = Dot3Rev(in->x, r[2], in->y, r[5], in->z, r[8]);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3Rev(in->x, r[0], in->y, r[3], in->z, r[6]);
        out->y = Dot3Rev(in->x, r[1], in->y, r[4], in->z, r[7]);
        out->z = Dot3Rev(in->x, r[2], in->y, r[5], in->z, r[8]);
    }
}

// Resets a car's body to rest at a matrix: position and orientation from it, velocity a along its z axis,
// contact points moved into place.
void ResetMassListCar(int car, const ValMatrix* mtx, f32 a) {
    MassSet* s = &gMassLists[car];
    ContactSet* c = &gContactSetLists[car];
    CxEntry* e = &gCxLists[car];
    CrossSet* x = &gCrossContactLists[car];
    MVec4 q;
    s->pos = MassVec(mtx->origin.x, mtx->origin.y, mtx->origin.z);
    MtxToQuat(mtx, &q);
    s->quat = MVec4(-q.x, -q.y, -q.z, q.w);
    s->rot[0] = mtx->basis[0];
    s->rot[1] = mtx->basis[1];
    s->rot[2] = mtx->basis[2];
    s->vA0 = MassVec(MassListZero(), MassListZero(), MassListZero());
    s->v90 = MassVec(MassListZero(), MassListZero(), MassListZero());
    ValVec3 v;
    v.x = mtx->basis[2].x * a;
    v.y = mtx->basis[2].y * a;
    v.z = mtx->basis[2].z * a;
    s->vel = v;
    s->v60 = MassVec(MassListZero(), MassListZero(), MassListZero());
    MLVec4 k(x->row[7]);
    f32 ix = a;
    f32 iy = a;
    f32 iz = a;
    f32 iw = a;
    c->v0 = MVec4(MassListZero(), MassListZero(), MassListZero(), MassListZero());
    c->v20 = MVec4(MassListZero(), MassListZero(), MassListZero(), MassListZero());
    c->v10 = MVec4(MassListZero(), MassListZero(), MassListZero(), MassListZero());
    ix /= k.x;
    iy /= k.y;
    iz /= k.z;
    iw /= k.w;
    c->v30 = MVec4(ix, iy, iz, iw);
    c->v80 = MVec4(MassListZero(), MassListZero(), MassListZero(), MassListZero());
    c->v190 = MVec4(MassListZero(), MassListZero(), MassListZero(), MassListZero());
    c->v1A0 = MVec4(MassListZero(), MassListZero(), MassListZero(), MassListZero());
    for (int i = 0; i < 4; i++) {
        c->nrm[i] = MVec4(MassListZero(), MassListOne(), MassListZero(), -100.0f);
        c->ref[i] = MassVec(MassListZero(), -100.0f, MassListZero());
        c->vD0[i] = MassVec(MassListZero(), MassListZero(), MassListZero());
        c->v90[i] = MVec4(MassListZero(), MassListZero(), MassListZero(), MassListZero());
        ValVec3 in;
        in.Set(x->row[i].x, x->row[i].y, x->row[i].z);
        ValVec3 out;
        MulVec(&out, &in, mtx);
        out.x += mtx->origin.x;
        out.y += mtx->origin.y;
        out.z += mtx->origin.z;
        c->wheel[i] = out;
    }
    memset(e, 0, sizeof(CxEntry));
    ResetGroundHint(e);
    lbl_8055E7A8 = 1;
}

void GetMassListWheelPos(int car, int i, ValVec3* out) {
    const ValVec3* p = &gContactSetLists[car].wheel[i];
    out->Set(p->x, p->y, p->z);
}

void GetCarContactSet(int car, ContactSet** out) { *out = &gContactSetLists[car]; }

void GetMassListCx(int car, CrossSet** out) { *out = &gCrossContactLists[car]; }

// Post-update passes (placeholders).
// A vector with a field-by-field copy (copied through float registers).
// MassVec3: rvec.h's RVec3.

// Blends contact i's surface normal and anchor towards a new contact (point pt, normal n) when it lies close
// to the old plane: fully replaced from 0.2 below the plane, unchanged above it.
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
    f32 base = PSVECDotProduct((const Vec*)&d, (const Vec*)&nrm);
    RVec3 e;
    e.x = p.x - pt->x;
    e.y = p.y - pt->y;
    e.z = p.z - pt->z;
    f32 pen = PSVECDotProduct((const Vec*)&e, (const Vec*)n) - base;
    if (pen > 0.2f || PSVECDotProduct((const Vec*)n, (const Vec*)&nrm) < -0.2f) {
        return;
    }
    f32 k = 2.5f * (0.2f + pen);
    k = MassListOne() < k ? MassListOne() : k;
    k = k > MassListZero() ? k : MassListZero();
    RVec3 nn(Lerp(n->x, nrm.x, k), Lerp(n->y, nrm.y, k), Lerp(n->z, nrm.z, k));
    nrm = nn;
    PSVECNormalize((const Vec*)&nrm, (Vec*)&nrm);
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
    *n = lbl_8055E78C;
}

static inline void GetGroundPointOrDefault(ValVec3* p, ValVec3* n, void* h, s32* surface) {
    if (!GetGroundAt(h, p, n, surface)) {
        n->x = 0.0f;
        n->y = 1.0f;
        n->z = 0.0f;
        p->y = -100.0f;
    }
}

static inline void fn_801BF198(ValVec3* out, const ValVec3* in) { out->Set(in->x, in->y, in->z); }

// Car post-update for one car: runs the contact solver on a scratch copy of its tables, keeps the
// result unless the car is frozen, resets it if its mass position went out of range and refreshes the
// per-wheel ground contacts.
static inline void PostUpdateCar(int car) {
    int i;
    s32 surface;
    memcpy(&lbl_80436D48[0], &gMassLists[car], sizeof(MassSet));
    memcpy(&lbl_80436D48[0xB], &gContactSetLists[car], sizeof(ContactSet));
    memcpy(&lbl_80436D48[0x2A], &gCrossContactLists[car], sizeof(CrossSet));
    lbl_8055A920 = car;
    fn_801BA088(lbl_80436D48, 0, 0xB, 0x2A);
    lbl_8055A920 = -1;
    if (!gMassListFlags[car]) {
        memcpy(&gMassLists[car], &lbl_80436D48[0], sizeof(MassSet));
        memcpy(&gContactSetLists[car], &lbl_80436D48[0xB], sizeof(ContactSet));
    }
    CxEntry* cx = &gCxLists[car];
    ContactSet* cs = &gContactSetLists[car];
    MassSet* m = &gMassLists[car];
    Vec3Storage p;
    fn_801BF198(&p, &m->pos);
    if (!IsPositionSane(&p)) {
        DebugPrint("CarPostUpdate: illegal mass position (%f %f %f)", p.x, p.y, p.z);
        m->pos = MassVec(0.0f, 100.0f, 0.0f);
        m->quat = MVec4(0.0f, 0.0f, 0.0f, 1.0f);
        m->vel = m->v60 = MassVec(0.0f, 0.0f, 0.0f);
        cs->v0 = cs->v10 = cs->v20 = cs->v30 = MVec4(0.0f, 0.0f, 0.0f, 0.0f);
        fn_801BF198(&p, &m->pos);
    }
    Vec3Storage up;
    fn_801BF198(&up, &m->rot[2]);
    for (i = 0; i < 4; i++) {
        Vec3Storage pt;
        fn_801BF198(&pt, &cs->wheel[i]);
        surface = 0xFF;
        VPos n(0.0f, 1.0f, 0.0f);
        GetGroundPointOrDefault(&pt, (ValVec3*)&n, cx, &surface);
        cx->surface[i] = surface;
        cs->nrm[i] = MVec4(n.x, n.y, n.z, pt.y);
        cs->ref[i] = MassVec(pt.x, pt.y, pt.z);
    }
}

void PostUpdateAllCars(void) {
    for (int car = 0; car < lbl_8055E78C; car++) {
        PostUpdateCar(car);
    }
}

void fn_801BF1B4(void) {}

void fn_801BF1B8(int car, u8 on) { gMassListFlags[car] = on; }

}  // extern "C"
