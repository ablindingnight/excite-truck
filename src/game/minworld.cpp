// Minimal world (0x802526E0-0x80253258): a tiny rigid-body sandbox where trucks are dropped on a
// ring of radius 325 around the origin and kept circling at a set speed. The slot table mirrors each
// body for the caller. Names are guesses apart from the timeout message.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/floatval.h"
#include "game/sqrtf.h"
#include "game/rvec.h"
#include "game/v2.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"

// Ring radius (name unproven). A whole number, so MWCC keeps the load.
const f32 kMWRingRadius = 325;

struct MWVec2 {
    f32 x, y;
};

// MWVec3: valvec3.h's ValVec3.
struct MWVec4 {
    MWVec4(void) {}
    // PROVISIONAL real XYZ-vector conversion; W remains unspecified as before.
    MWVec4(const ValVec3& value) {
        x = value.x;
        y = value.y;
        z = value.z;
    }
    MWVec4(f32 ax, f32 ay, f32 az) {
        x = ax;
        y = ay;
        z = az;
    }
    f32 x, y, z, w;
};

struct MWMtx {
    ValVec3 x;    // offset 0x0
    ValVec3 y;    // offset 0xC
    ValVec3 z;    // offset 0x18
    ValVec3 pos;  // offset 0x24
};

// A simulated body (0xB0).
struct MWBody {
    MWVec4 pos;    // offset 0x0
    MWVec4 x;      // offset 0x10
    MWVec4 y;      // offset 0x20
    MWVec4 z;      // offset 0x30
    MWVec4 f40;    // offset 0x40
    MWVec4 vel;    // offset 0x50
    MWVec4 accel;  // offset 0x60
    u8 pad70[0xB0 - 0x70];
};

struct MWWheel {
    ValVec3 pos;  // offset 0x0
    u8 padC[0x10 - 0xC];
};

// The solver's 4-vector record (copied by value).
struct MWSolVec {
    MWSolVec(void) {}
    FloatVal W(void) const { return FloatVal(w); }
    f32 x, y, z, w;
};

 /* Helper name unproven */
static inline MWSolVec MWSolVec4(f32 x, f32 y, f32 z, f32 w) {
    MWSolVec v;
    v.y = y;
    v.x = x;
    v.z = z;
    v.w = w;
    return v;
}

// MWV3: rvec.h's RVec3.

// Game-side 4-vector, the same family as carbody's CbVec4. Names unproven.
struct MWV4 {
    MWV4(void) {}
    MWV4(MWSolVec s) {
        SetWP(s.W(), RVec3(s.x, s.y, s.z));
    }
    MWV4& operator=(MWSolVec s) {
        SetWP(s.W(), RVec3(s.x, s.y, s.z));
        return *this;
    }
    void SetWP(FloatVal w_, const RVec3& p) {
        x = p.x;
        y = p.y;
        z = p.z;
        w = w_;
    }
    MWSolVec Sol(void) const { return MWSolVec4((*this)[0], (*this)[1], (*this)[2], (*this)[3]); }
    f32& operator[](int i) { return (&x)[i]; }
    // PROVISIONAL const lane-query boundary: return the actual loaded field value.
    f32 operator[](int i) const { f32 value = (&x)[i]; return value; }
    f32 x, y, z, w;
};

// Per-body wheel state (0x1F0).
struct MWWheels {
    MWSolVec drop;  // offset 0x0
    MWSolVec spin;  // offset 0x10
    u8 pad20[0x1F0 - 0x20];
};

struct MWContacts {
    MWWheel w[4];  // offset 0x0
    u8 pad40[0x190 - 0x40];
};

// What the caller sees of each body (0x78).
struct MWSlot {
    MWSlot(void) {}
    MWMtx mtx;     // offset 0x0
    u8 valid;      // offset 0x30
    ValVec3 f34;    // offset 0x34
    f32 h[4];      // offset 0x40
    MWV4 spin;     // offset 0x50
    ValVec3 vel;    // offset 0x60
    ValVec3 avel;   // offset 0x6C
};

struct MWCar {
    u8 pad0[0x12C];
    ValVec3 f12C;  // offset 0x12C
    
};

struct MWSpeed {
    s32 f0;
    f32 speed;  // offset 0x4
};

extern "C" {
double sqrt(double x);
double sin(double x);
double cos(double x);
double fmod(double x, double y);
void* memset(void* p, int c, u32 n);
f32 GetRandomFloatInRange(int seed, f32 lo, f32 hi);  // random float
void FreeMassList(void);
void AddMassListCar(void);
void fn_801BDA70(MWCar* c);
void ApplyCarSetupToPhysics(int i, const MWCar* c);
void ResetMassListCar(int i, MWMtx* m, f32 a);
void GetMassListArrays(MWBody** bodies, MWWheels** wheels, MWContacts** contacts, void* d, int* n);
void PostUpdateAllCars(void);
void fn_801BF1B4(void);
f32 GetHeightfieldHeight(ValVec3* normal, f32 x, f32 z);  // terrain height
void DebugPrint(const char* fmt, ...);
}

extern f32 __float_epsilon[];  // FLT_EPSILON

#define NearZero(x) ((f32)__fabs(x) <= __float_epsilon[0])

s32 gMinWorldBodyCount;      // body count
MWSpeed gMinWorldTargetSpeed;  // target speed
u8 gMinWorldReleased;
f32 gMinWorldStepTime;  // step accumulator
u8 gMinWorldTimeoutWarned;
MWSlot gMinWorldSlots[2];

static inline void Rotate(MWVec2* v, f32 a) {
    f32 x = v->x;
    f32 c = cos(a);
    f32 s = sin(a);
    v->x = v->x * c - v->y * s;
    v->y = x * s + v->y * c;
}

static inline void Perp(MWVec2* v) {
    f32 t = v->x;
    v->x = -v->y;
    v->y = t;
}

static inline void XZ(ValVec3* o, const MWVec2* v) {
    o->x = v->x;
    o->y = 0.0f;
    o->z = v->y;
}

static inline void Scale3(ValVec3* o, f32 k) {
    o->x *= k;
    o->y *= k;
    o->z *= k;
}

extern "C" {

void GetRandomRingFrame(MWMtx* m) {
    f32 a = GetRandomFloatInRange(0, 0.0f, 6.2831855f);
    MWVec2 d;
    d.x = 1.0f;
    d.y = 0.0f;
    Rotate(&d, a);
    XZ(&m->pos, &d);
    Scale3(&m->pos, kMWRingRadius);
    m->pos.y = 4.0f + GetHeightfieldHeight(0, m->pos.x, m->pos.z);
    XZ(&m->x, &d);
    Perp(&d);
    XZ(&m->z, &d);
    PSVECCrossProduct((const Vec*)&m->z, (const Vec*)&m->x, (Vec*)&m->y);
}


/* Helper name unproven */ static inline void Scale3(RVec3* v, f32 k) { v->x = v->x * k; v->y = v->y * k; v->z = v->z * k; }
// PROVISIONAL complete XYZ installation returns the actual working record.
static inline RVec3& MWInstallDirection3(RVec3* dst, f32 x, f32 y, f32 z) {
    dst->x = x;
    dst->y = y;
    dst->z = z;
    return *dst;
}
void KeepBodyOnRing(MWBody* b, f32 speed) {
    MWVec4 p(b->pos.x, b->pos.y, b->pos.z);
    ValVec3 velocity;
    RVec3 a;
    // PROVISIONAL working-set declaration order and snapshot boundary.
    // Read the complete actual orientation; the middle row's stores survive
    // even though this response consumes only X/Z (as in the retail body).
    RVec3 axisZ, axisY, axisX;
    ValVec3 n;
    MWVec2 d;
    d.x = p.x;
    d.y = p.z;
    MWVec2 e;
    f32 len;
    if (d.x * d.x + d.y * d.y < 1.0f) {
        d.x = 1.0f;
        d.y = 0.0f;
    }
    len = sqrt(Len2(d.x, d.y));
    if (!(FAbs(len) <= __float_epsilon[0])) {
        f32 k = kMWRingRadius / len;
        d.x = d.x * k;
        d.y = d.y * k;
    }
    p.x = d.x;
    p.z = d.y;
    b->pos = MWVec4(p.x, p.y, p.z);
    e = d;
    {
        f32 k = 1.0f / SqrtF(e.x * e.x + e.y * e.y);
        e.x = e.x * k;
        e.y = e.y * k;
    }
    MWVec2 t = e;
    {
        Perp(&t);
    }
    len = SqrtF(Len2(t.x, t.y));
    if (!(FAbs(len) <= __float_epsilon[0])) {
        f32 k = speed / len;
        t.x = t.x * k;
        t.y = t.y * k;
    }
    {
        velocity.y = b->vel.y;
        velocity.x = t.x;
        velocity.z = t.y;
        b->vel = MWVec4(velocity);
        RVec3& acceleration = MWInstallDirection3(&a, b->accel.x, b->accel.y, b->accel.z);
        f32 h;
        f32 depth;
        { // PROVISIONAL complete response snapshot, actual caller body root.
            axisZ.Set(b->z.x, b->z.y, b->z.z);
            axisY.Set(b->y.x, b->y.y, b->y.z);
            axisX.Set(b->x.x, b->x.y, b->x.z);
        }
        V2C zz(axisZ.x, axisZ.z);
        acceleration.y = -2.5f * AddScaledF(zz.x * e.x, e.y, zz.y);
        h = GetHeightfieldHeight(&n, p.x, p.z);
        depth = p.y - h;
        depth = 0.0f > depth ? 0.0f : depth;
        if (depth > 1.5f) {
            f32 u = PSVECDotProduct((const Vec*)&n, (const Vec*)&axisZ);
            f32 v = -PSVECDotProduct((const Vec*)&n, (const Vec*)&axisX);
            f32 u3 = Mul(u * u, u);
            f32 v3 = Mul(v * v, v);
            // Two complete scaled-vector additions; keep each lane X then Z.
            acceleration.x = acceleration.x + axisX.x * u3;
            acceleration.y = acceleration.y + axisX.y * u3;
            acceleration.z = acceleration.z + axisX.z * u3;
            acceleration.x = acceleration.x + axisZ.x * v3;
            acceleration.y = acceleration.y + axisZ.y * v3;
            acceleration.z = acceleration.z + axisZ.z * v3;
            Scale3(&acceleration, 0.98f);
        }
        b->accel = MWVec4(acceleration.x, acceleration.y, acceleration.z);
    }
}

void ResetMinWorldCar(int i) {
    MWMtx m;
    GetRandomRingFrame(&m);
    ResetMassListCar(i, &m, 30.0f);
}

void ShutdownMinWorld(void) {
    FreeMassList();
    gMinWorldBodyCount = 0;
}

void CreateMinWorldCar(void) {
    int i = gMinWorldBodyCount++;
    AddMassListCar();
    {
        MWCar c;
        fn_801BDA70(&c);
        ApplyCarSetupToPhysics(i, &c);
    }
    memset(&gMinWorldSlots[i], 0, sizeof(MWSlot));
    ResetMinWorldCar(i);
    gMinWorldSlots[i].valid = 1;
}

void ReleaseMinWorld(void) {
    gMinWorldReleased = 1;
    gMinWorldBodyCount--;
}


void UpdateMinWorldSlots(void) {
    MWWheels* w;
    MWBody* bodies;
    MWWheels* wheels;
    MWWheel* c;
    int i;
    MWContacts* contacts;
    s32 d;
    MWBody* b;
    MWSlot* s;
    int n;
    GetMassListArrays(&bodies, &wheels, &contacts, &d, &n);
    for (i = 0; i < n; i++) {
        KeepBodyOnRing(&bodies[i], gMinWorldTargetSpeed.speed);
    }
    PostUpdateAllCars();
    for (i = 0; i < n; i++) {
        s = &gMinWorldSlots[i];
        b = &bodies[i];
        w = &wheels[i];
        c = contacts[i].w;
        int j;
        s->mtx.pos.Set(b->pos.x, b->pos.y, b->pos.z);
        s->mtx.x.Set(b->x.x, b->x.y, b->x.z);
        s->mtx.y.Set(b->y.x, b->y.y, b->y.z);
        s->mtx.z.Set(b->z.x, b->z.y, b->z.z);
        s->vel.Set(b->vel.x, b->vel.y, b->vel.z);
        s->avel.Set(b->accel.x, b->accel.y, b->accel.z);
        MWV4 drop(w->drop);
        s->spin = w->spin;
        for (j = 0; j < 4; j++) {
            s->spin[j] = fmod(6.2831855f + s->spin[j], 6.2831855f);
            RVec3 p(c[j].pos.x, c[j].pos.y, c[j].pos.z);
            s->h[j] = drop[j] + p.y;
        }
        w->spin = s->spin.Sol();
        s->valid = 1;
    }
    fn_801BF1B4();
}

void UpdateMinWorld(f32 dt) {
    int n = 0;
    gMinWorldStepTime = gMinWorldStepTime + 1.5f * dt;
    while (gMinWorldStepTime > 0.0f) {
        UpdateMinWorldSlots();
        gMinWorldStepTime = gMinWorldStepTime - 0.0192f;
        if (++n > 10) {
            if (!gMinWorldTimeoutWarned) {
                gMinWorldTimeoutWarned = 1;
                DebugPrint("%s", "minworld: loop timeout!");
            }
            gMinWorldStepTime = 0.0f;
            break;
        }
    }
}

void GetMinWorldSlot(int i, MWSlot* out) { *out = gMinWorldSlots[i]; }

void SetupMinWorldCar(int i, const MWCar* car) {
    gMinWorldSlots[i].f34 = car->f12C;
    ApplyCarSetupToPhysics(i, car);
    if (!gMinWorldSlots[i].valid) {
        ResetMinWorldCar(i);
    } else {
        MWMtx m = gMinWorldSlots[i].mtx;
        m.pos.y = 3.0f + GetHeightfieldHeight(0, m.pos.x, m.pos.z);
        ResetMassListCar(i, &m, 30.0f);
    }
}
}
