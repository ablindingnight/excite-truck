// Stunt car effects (0x802A9F30-0x802AC0E8): the air-stream trails behind a car doing a stunt,
// re-entry puffs, the invincible-car sparks and the stunt fog colour, plus the menu copies of
// the emitter setup. Names are guesses apart from the allocation tags and file names.
#include "game/common.h"
#include "game/partparams.h"
#include "game/raceopts.h"
#include "game/plainvec.h"
#include "macros.h"
#include <revolution/MTX.h>

struct StuntCar {
    Vec axes[3];  // offset 0x0
    Vec pos;      // offset 0x24
    u8 pad30[0x34 - 0x30];
    ValVec3 vel;  // offset 0x34
    ValVec3 spin; // offset 0x40
    f32 height;   // offset 0x4C
    u8 pad50[0x68 - 0x50];
    u32 flags;  // offset 0x68
    u8 pad6C[0xAC - 0x6C];
    Vec wheel1;  // offset 0xAC
    u8 padB8[0x118 - 0xB8];
    u8 crashed;  // offset 0x118
    u8 pad119[0x124 - 0x119];
    Vec wheel3;  // offset 0x124
};

#include "game/scolor.h"
#include "game/mathutil.h"
#include "game/vecmul.h"
#include "game/tscale.h"
#include "game/rvec.h"
#include "game/tadds.h"
#include "game/round.h"
#include "game/nearzero.h"

extern "C" {
int RandomIntInRange(int seed, int lo, int hi);  // random int
f32 GetRandomFloatInRange(int seed, f32 lo, f32 hi);  // random float
int GetViewCar(int view);
f32 GetWorldFrameTime(void);
int GetViewTargetCar(int view);
s32 GetCarSecondLodModel(void* model);
void RegisterEventHandler(int (*h)(const void* ev), u8 type);
void EventUnInstallHandler(int (*h)(const void* ev));
s32 GetEfxCarCount(void);
const StuntCar* GetEfxCar(s32 i);
f32 EfxRandomFloat(f32 lo, f32 hi);
void fn_8028DFFC(void);
void fn_8028E024(void);
void SetParticleTimeStep(f32 t);
void UpdateAllItems(void);
void DrawParticleSystems(int a);
void* CreateParticleSystem(PartParams* desc, const char* name, const char* tex);
void DestroyParticleSystem(void* e);
void EmitParticles(void* e, const ValVec3* p, const ValVec3* v);
void EmitParticleTrail(void* e, const ValVec3* p, const ValVec3* v, f32 spin);
// The stunt effects hand the emitters copies of the position and velocity (the Wii passes them as
// by-value aggregates); partman takes const pointers.
static inline void EmitCopy(void* e, ValVec3 p, ValVec3 v) { EmitParticles(e, &p, &v); }
static inline void EmitCopySpin(void* e, ValVec3 p, ValVec3 v, f32 spin) { EmitParticleTrail(e, &p, &v, spin); }
u8 SetFogEnabled(u8 a);
void SetBackgroundColor(f32 a, f32 b, f32 c);
void GetFogRange(f32* a, f32* b, f32* c);
void GetModelBox(s32 model, f32* box);
void* GetCameraMatrix(void);
void BeginTexturedDrawWorld(s32 tex);
void EndTexturedDraw(void);
int BeginStripDraw(int n);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int idx);
void EndStripDraw(void);
u32 SetFogColor(u32 color);
s32 LoadTextureByName(const char* name, int flags);
void gxForgetTexture(s32 tex);
double cos(double x);
double sin(double x);
double fmod(double x, double y);
}

void* operator new(size_t size, const char* name);
void* operator new[](size_t size, const char* name);

extern void* gCarModels[];  // car models
extern f32 __float_epsilon[];    // FLT_EPSILON










// One car's stunt effects.
struct StuntPart {
    StuntPart(void);
    Vec pts[16];      // offset 0x0
    f32 phase;        // offset 0xC0
    u8 trig;          // offset 0xC4
    f32 grow;         // offset 0xC8
    f32 alpha;        // offset 0xCC
    f32 facing;       // offset 0xD0
    f32 power;        // offset 0xD4
    f32 hold;         // offset 0xD8
    u8 reentry;       // offset 0xDC
    f32 reentryAmt;   // offset 0xE0
    f32 fogT;         // offset 0xE4
    u32 fogColor;     // offset 0xE8
    u8 spark;         // offset 0xEC
    f32 sparkAmt;     // offset 0xF0
    u8 sparkFlip;     // offset 0xF4
    f32 sizeX;        // offset 0xF8
    f32 sizeZ;        // offset 0xFC
    f32 sizeY;        // offset 0x100
    s32 index;        // offset 0x104
};

struct StuntEmitters {
    // Helper names unproven: the stack order shows each descriptor sits in its own inline.
    void MakeTrail(void) {
        PartParams r;
        r.maxParticles = 0x60;
        r.maxLife = 0.5f;
        r.spewRate = 1.0f;
        r.type = 2;
        r.shading = 0.5f;
        r.priority = 5;
        r.spread = ValV3(0.0f, 0.0f, 0.0f);
        r.velScale = ValV3(1.0f, 1.0f, 1.0f);
        r.upKick = 0.0f;
        r.angSpread = 3.0f;
        r.gravity = 0.0f;
        r.drag = 0.1f;
        r.blueRamp = -0.2f;
        r.greenRamp = -0.2f;
        r.redRamp = -0.2f;
        r.blueConst = 1.1f;
        r.greenConst = 1.1f;
        r.redConst = 1.1f;
        r.alphaRamp = -0.2f;
        r.alphaConst = 0.2f;
        r.sizeRamp = 0.2f;
        r.sizeConst = 1.8f;
        r.angRamp = 0.8f;
        r.angConst = 1.0f;
        e1 = CreateParticleSystem(&r, "reentry", "entrypuff.tex");
    }
    void MakeSpark(void) {
        PartParams e;
        f32 t2;
        f32 g;
        f32 t;
        t = 0.3f;
        t2 = t * t;
        e.maxParticles = 300;
        e.maxLife = t;
        e.spewRate = 1.0f;
        e.type = 2;
        e.shading = 0.5f;
        e.priority = 5;
        e.spread = ValV3(0.0f, 1.0f, 0.0f);
        e.velScale = ValV3(1.05f, 1.0f, 1.05f);
        e.upKick = 0.0f;
        e.angSpread = 4.0f;
        e.gravity = 0.0f;
        e.drag = 0.1f;
        e.redRamp = -0.2f;
        e.greenRamp = -0.2f;
        e.blueRamp = -0.2f;
        e.redConst = 1.0f;
        e.greenConst = 1.0f;
        e.blueConst = 1.0f;
        e.alphaRamp = 0.0f;
        e.alphaConst = 3.9f;
        g = -1.499f * (4.0f / t2);
        e.sizeAccel = g;
        e.sizeRamp = (-0.001f - 0.5f * g * t2) / t;
        e.sizeConst = 0.001f;
        e.angRamp = 0.0f;
        e.angConst = 2.0f;
        e0 = CreateParticleSystem(&e, "invcblespark", "spark.tex");
    }
    StuntEmitters(void) {
        MakeSpark();
        MakeTrail();
    }
    ~StuntEmitters(void) {
        DestroyParticleSystem(e0);
        DestroyParticleSystem(e1);
    }
    void* e0;  // offset 0x0
    void* e1;  // offset 0x4
};

struct SavedFog {
    u32 color;
    f32 a;
    f32 b;
    f32 c;
};

struct StuntPowerEv {
    s32 index;  // offset 0x0
    f32 power;  // offset 0x4
    u8 hold;    // offset 0x8
};

struct StuntSparkEv {
    s32 index;  // offset 0x0
    u8 flip;    // offset 0x4
};

ModuleTag lbl_8055F918;
UnkStaticFFFF lbl_8055F920;
StuntEmitters* gStuntEmittersPtr;
StuntPart* gStuntParts;
bool lbl_8055F92C;
u8 lbl_8055F92D;
SavedFog gSavedStuntFog;

s32 gStuntAirstreamTexture = -2;  // trail texture
s32 gStuntEntryPuffTexture = -2;  // spark texture
f32 lbl_8055CC68 = 1.0f / 7.0f;
f32 lbl_8055CC6C = 0.8f;
s32 lbl_8055CC70 = 150;
s32 lbl_8055CC74 = 255;
s32 lbl_8055CC78 = 150;

extern "C" {

int HandleStuntPowerEvent(const void* ev) {
    const StuntPowerEv* e = (const StuntPowerEv*)ev;
    gStuntParts[e->index].trig = 1;
    gStuntParts[e->index].power = e->power;
    gStuntParts[e->index].hold = e->hold;
    return 0xC;
}

int StuntReentryHandler(const void* ev) {
    gStuntParts[*(const s32*)ev].reentry = 1;
    return 4;
}

int HandleStuntSparkEvent(const void* ev) {
    const StuntSparkEv* e = (const StuntSparkEv*)ev;
    gStuntParts[e->index].spark = 1;
    gStuntParts[e->index].sparkFlip = e->flip;
    return 8;
}

void ResetStuntPartData(StuntPart* p) {
    for (int i = 0; i < 16; i++) {
        p->pts[i].x = 0.0f;
        p->pts[i].y = 0.0f;
        p->pts[i].z = 0.0f;
    }
    p->phase = 0.0f;
    p->trig = 0;
    p->alpha = 0.0f;
    p->grow = 0.0f;
    p->facing = 0.0f;
    p->power = 0.0f;
    p->hold = 0.0f;
}

void InitStuntPart(StuntPart* p) {
    p->reentry = 0;
    p->reentryAmt = 0.0f;
    p->fogT = 0.5f;
    p->fogColor = -1;
}

void ClearStuntSparks(StuntPart* p) {
    p->spark = 0;
    p->sparkAmt = 0.0f;
}

// Projects v onto the plane of a and b.
void ProjectVectorOntoPlane(Vec* out, const Vec* v, const Vec* a, const Vec* b) {
    f32 da = PSVECDotProduct(v, a);
    f32 db = PSVECDotProduct(v, b);
    Vec ta;
    Vec tb;
    TScale(&ta, a, da);
    TScale(&tb, b, db);
    out->x = ta.x + tb.x;
    out->y = ta.y + tb.y;
    out->z = ta.z + tb.z;
}

void MeasureStuntPart(int idx) {
    StuntPart* p = &gStuntParts[idx];
    f32 box[6];
    GetModelBox(GetCarSecondLodModel((u32)idx < 8 ? gCarModels[idx] : 0), box);
    p->sizeX = box[1] - box[0];
    p->sizeY = box[3] - box[2];
    p->sizeZ = box[5] - box[4];
}


}
template <class T>
static inline void SetXYZ(T* v, f32 x, f32 y, f32 z) { /* Helper name unproven */
    v->x = x;
    v->y = y;
    v->z = z;
}
extern "C" {

/* Helper unproven: a function retail compiled here and the linker stripped (nothing calls it). It is known only by
   its constants: -1, 1, 3, 2 enter the pool between InitStuntPart and UpdateStuntTrail, and 3 is not read by UpdateStuntTrail.
   The body (clamp to -1..1, then the 3 - 2t smoothing) is a guess that creates them in that order. */
static f32 Smooth(f32 t) {
    t = MIN(MAX(t, -1.0f), 1.0f);
    return t * t * (3.0f - 2.0f * t);
}


static inline f32 TrailAlpha(f32 growth, f32 power) {
    f32 fraction = MIN(1.0f, (power - 0.35f) / 0.65f);
    fraction = MAX(fraction, 0.0f);
    return Lerp(0.0f, growth, fraction);
}

void UpdateStuntTrail(StuntPart* p, const StuntCar* car, f32 dt) {
    p->phase = fmod(p->phase + 8.0f * dt, 1.0);
    if (p->power >= 0.35f && !p->hold && p->trig) {
        p->trig = 0;
        f32 growth = MIN(p->grow + 2.0f * dt, 1.0f);
        p->grow = growth;
        p->alpha = TrailAlpha(p->grow, p->power);
    } else {
        p->grow = MAX(p->grow - 5.0f * dt, 0.0f);
        p->alpha = MAX(p->alpha - 5.0f * dt, 0.0f);
    }
    if (car->crashed) {
        p->alpha = 0.0f;
    }
    if (car->flags & 8) {
        p->alpha = 0.0f;
    }
    if (p->alpha >= 0.01f) {
        Vec w[2];
        Vec s[2];
        Vec n;
        Vec c;
        Vec sum;
        SetXYZ(&w[0], car->wheel1.x, 0.0f, car->wheel1.z);
        SetXYZ(&w[1], car->wheel3.x, 0.0f, car->wheel3.z);
        MulVec(&w[0], &w[0], car->axes);
        MulVec(&w[1], &w[1], car->axes);
        ProjectVectorOntoPlane(&n, (const Vec*)&car->spin, &car->axes[0], &car->axes[2]);
        if (PSVECDotProduct(&n, &n) > 0.1f * 0.1f) {
            PSVECNormalize(&n, &n);
            f32 facing = PSVECDotProduct(&n, &car->axes[2]);
            p->facing = MAX(0.0f, facing);
            f32 best = -9999.9f;
            PSVECCrossProduct(&n, &car->axes[1], &c);
            for (u32 j = 0; j < 2; j++) {
                f32 m = PSVECMag(&w[j]);
                f32 d = (f32)__fabs(PSVECDotProduct(&c, &w[j]) / m);
                if (d > best) {
                    best = d;
                    s[0] = w[j];
                    TScale(&s[1], &w[j], -1.0f);
                }
            }
            p->pts[0].x = s[0].x + car->pos.x;
            p->pts[0].y = s[0].y + car->pos.y;
            p->pts[0].z = s[0].z + car->pos.z;
            p->pts[1].x = s[1].x + car->pos.x;
            p->pts[1].y = s[1].y + car->pos.y;
            p->pts[1].z = s[1].z + car->pos.z;
            const f32 stepTime = (f32)AbsD(dt);
            for (int i = 1; i < 8; i++) {
                Vec a = *(const Vec*)&car->spin;
                f32 t = i / 8.0f;
                Vec b = n;
                f32 m = -PSVECMag((const Vec*)&car->vel);
                f32 unitWeight = 1.0f;
                f32 k = m * lbl_8055CC68;
                // the scale arrives as an inline parameter (mathutil Mul) to keep the retail single-precision multiply
                TScale(&a, &a, Mul(unitWeight, t * k));
                TScale(&b, &b, Mul(unitWeight, (1.0f - t) * k));
                sum.x = b.x + a.x;
                sum.y = b.y + a.y;
                sum.z = b.z + a.z;
                TAddS(&p->pts[i * 2], &p->pts[i * 2 - 2], &sum, 0.125f);
                TAddS(&p->pts[i * 2 + 1], &p->pts[i * 2 - 1], &sum, 0.125f);
                if (!(stepTime <= __float_epsilon[0]) && EfxRandomFloat(0.0f, 1.0f) < p->alpha * p->facing &&
                    EfxRandomFloat(0.0f, 1.0f) > t) {
                    f32 r = EfxRandomFloat(0.25f, 0.75f);
                    Vec q;
                    SetXYZ(&q, Lerp(p->pts[i * 2].x, p->pts[i * 2 + 1].x, r), Lerp(p->pts[i * 2].y, p->pts[i * 2 + 1].y, r), Lerp(p->pts[i * 2].z, p->pts[i * 2 + 1].z, r));
                    TAddS(&q, &q, &car->axes[1], -1.0f);
                    EmitCopy(gStuntEmittersPtr->e1, *(ValVec3*)&q, car->vel);
                }
            }
        } else {
            p->facing = 0.0f;
        }
    }
}

/* Helper name unproven. */
static inline RVec3 CarEllipsePoint(const StuntCar* car, f32 ang, f32 rx, f32 rz) {
    ValVec3 x = *(const ValVec3*)&car->axes[0];
    ValVec3 z = *(const ValVec3*)&car->axes[2];
    RVec3 pos = *(const RVec3*)&car->pos;
    TAddS(&pos, &pos, &x, rx * (f32)cos(ang));
    TAddS(&pos, &pos, &z, rz * (f32)sin(ang));
    return pos;
}

void UpdateStuntReentry(StuntPart* p, const StuntCar* car, f32 dt) {
    f32 hx = 0.5f * p->sizeX;
    f32 hz = 0.5f * p->sizeZ;
    f32 hy = 0.5f * p->sizeY;
    if (p->reentry) {
        p->reentry = 0;
        p->reentryAmt = MIN(p->reentryAmt + 8.0f * dt, 1.0f);
    } else {
        p->reentryAmt = MAX(p->reentryAmt - 8.0f * dt, 0.0f);
    }
    if ((f32)__fabs(dt) <= __float_epsilon[0]) {
        return;
    }
    if (EfxRandomFloat(0.0f, 1.0f) < p->reentryAmt) {
        f32 ang = EfxRandomFloat(-3.1415927f, 3.1415927f);
        RVec3 pos = CarEllipsePoint(car, ang, hx, hz);
        TAddS(&pos, &pos, &car->axes[1], EfxRandomFloat(0.0f, 2.0f * hy));
        ValVec3 vel = car->vel;
        if (car->height >= 1.5f - __float_epsilon[0]) {
            EmitCopySpin(gStuntEmittersPtr->e0, pos, vel, 1.0f);
        }
    }
}

void UpdateSparkAmount(StuntPart* p, const StuntCar* car, f32 dt) {
    GetViewTargetCar(0);
    if (p->spark) {
        p->spark = 0;
        p->sparkAmt = MIN(p->sparkAmt + 2.0f * dt, 1.0f);
    } else if (car->crashed) {
        p->sparkAmt = 0.0f;
    } else {
        p->sparkAmt = MAX(p->sparkAmt - 2.0f * dt, 0.0f);
    }
    if (car->flags & 8) {
        p->sparkAmt = 0.0f;
    }
}

void DrawStuntTrail(void* cam, StuntPart* p, const StuntCar* car) {
    BeginTexturedDrawWorld(gStuntAirstreamTexture);
    GetViewCar(-1);
    if (p->alpha > 0.01f) {
        BeginStripDraw(16);
        f32 phase = p->phase;
        for (int i = 0; i < 16; i++) {
            Vec v;
            v.x = p->pts[i].x;
            v.y = p->pts[i].y;
            v.z = p->pts[i].z;
            int k = 0;
            if (i > 1) {
                k = (16 - (i + 1)) / 2;
            }
            f32 f = k / 8.0f;
            u8 r = lbl_8055CC70;
            u8 g = lbl_8055CC78;
            u8 b = lbl_8055CC74;
            u32 color = ARGB(Round(lbl_8055CC6C * (f * (255.0f * (p->alpha * p->facing)))), r, g, b);
            AddStripDrawVertex(v.x, v.y, v.z, (i % 2) ? 0.0f : 1.0f, phase - f, color, 1);
        }
        EndStripDraw();
    }
    EndTexturedDraw();
}

void fn_802AAF00(void* cam, StuntPart* p, const StuntCar* car) {}

void DrawStuntSparks(void* cam, const StuntPart* p, const StuntCar* car) {
    PlainValMatrix m = *(const PlainValMatrix*)car;
    if (p->sparkAmt > 0.001f) {
        BeginTexturedDrawWorld(gStuntEntryPuffTexture);
        for (int k = 0; k < 2; k++) {
            BeginStripDraw(10);
            for (int j = 0; j < 5; j++) {
                f32 fj = j;
                f32 ang = 1.5707964f + 1.75f * ((fj - 1.0f) / 5.0f) + (k ? 3.1415927f : 0.0f);
                if (p->sparkFlip) {
                    ang *= -1.0f;
                }
                f32 cx = p->sizeZ * (f32)cos(ang) / 2.0f;
                f32 sz = p->sizeZ * (f32)sin(ang) / 2.0f;
                Vec v[2];
                for (int i = 0; i < 2; i++) {
                    v[i].x = m.origin.x + m.basis[0].x * cx;
                    v[i].y = m.origin.y + m.basis[0].y * cx;
                    v[i].z = m.origin.z + m.basis[0].z * cx;
                    v[i].x = v[i].x + m.basis[2].x * sz;
                    v[i].y = v[i].y + m.basis[2].y * sz;
                    v[i].z = v[i].z + m.basis[2].z * sz;
                    f32 h = i ? p->sizeY / 2.0f - 0.4f : 0.4f + p->sizeY / 2.0f;
                    TAddS(&v[i], &v[i], (const Vec*)&m.basis[1], h);
                    u32 color = Round(255.0f * p->sparkAmt) << 24 | 0xFFFFFF;
                    AddStripDrawVertex(v[i].x, v[i].y, v[i].z, i ? 1.0f : 0.0f, 1.0f - fj / 4.0f, color, 1);
                }
            }
            EndStripDraw();
        }
        EndTexturedDraw();
    }
}

void ResetStuntParts(void);

void InitializeStuntEffects(void) {
    gStuntParts = new ("efxstuntcar") StuntPart[8];
    gStuntEmittersPtr = new ("stuntpart") StuntEmitters;
    ResetStuntParts();
    gStuntAirstreamTexture = LoadTextureByName("airstrm.tex", 0);
    gStuntEntryPuffTexture = LoadTextureByName("entrypuff.tex", 0);
    RegisterEventHandler(HandleStuntPowerEvent, 15);
    RegisterEventHandler(StuntReentryHandler, 16);
    RegisterEventHandler(HandleStuntSparkEvent, 17);
    lbl_8055F92C = GetWorldRaceOpts()->type == 0x180304;
}

}  // extern "C"

StuntPart::StuntPart(void) {}

extern "C" {

void FreeStuntParts(void) {
    lbl_8055F92C = 0;
    EventUnInstallHandler(HandleStuntPowerEvent);
    EventUnInstallHandler(StuntReentryHandler);
    EventUnInstallHandler(HandleStuntSparkEvent);
    delete gStuntEmittersPtr;
    gStuntEmittersPtr = 0;
    delete[] gStuntParts;
    gStuntParts = 0;
    gxForgetTexture(gStuntAirstreamTexture);
    gStuntAirstreamTexture = -2;
    gxForgetTexture(gStuntEntryPuffTexture);
    gStuntEntryPuffTexture = -2;
}

void ResetStuntParts(void) {
    for (int i = 0; i < 8; i++) {
        StuntPart* p = &gStuntParts[i];
        p->index = i;
        ResetStuntPartData(p);
        InitStuntPart(p);
        ClearStuntSparks(p);
    }
}

void UpdateStuntParts(f32 dt) {
    int n = GetEfxCarCount();
    for (int i = 0; i < n; i++) {
        const StuntCar* car = GetEfxCar(i);
        StuntPart* p = &gStuntParts[i];
        MeasureStuntPart(i);
        UpdateStuntTrail(p, car, dt);
        UpdateStuntReentry(p, car, dt);
        UpdateSparkAmount(p, car, dt);
    }
}

void fn_802AB6D0(void) {}

void DrawAllStuntParts(void) {
    int n = GetEfxCarCount();
    void* cam = GetCameraMatrix();
    for (int i = 0; i < n; i++) {
        const StuntCar* car = GetEfxCar(i);
        StuntPart* p = &gStuntParts[i];
        DrawStuntTrail(cam, p, car);
        fn_802AAF00(cam, p, car);
        DrawStuntSparks(cam, p, car);
    }
}


static inline u32 FogColor(void) {
    return ARGB(0xFF, RandomIntInRange(0, 240, 255), RandomIntInRange(0, 250, 255), RandomIntInRange(0, 140, 255));
}

void fn_802AB770(int idx) {
    int low;
    int up;
    u8 b;
    u32 color;
    f32 jump;
    u8 g;
    f32 z;
    u8 r;
    f32 h;
    f32 dt;
    int on;
    StuntPart* p;
    const StuntCar* car;

    p = &gStuntParts[idx];
    car = GetEfxCar(idx);

    dt = GetWorldFrameTime();
    if (!((f32)__fabs(dt) <= __float_epsilon[0])) {

        r = RandomIntInRange(0, 140, 255);
        g = RandomIntInRange(0, 250, 255);
        b = RandomIntInRange(0, 240, 255);
        p->fogColor = ARGB(0xFF, b, g, r);
    }
    h = car->height;
    if (lbl_8055F92C) {
        h = 10.0f;
    }
    if (p->fogT > 0.5f) {
        p->fogT = EfxRandomFloat(0.2f, 0.3f);
    } else {
        p->fogT = p->fogT + 0.25f * dt;
    }
    jump = 0.0f;
    if (!NearZero(dt)) {
        jump = 500.0f * (int)EfxRandomFloat(0.0f, 1.0f);
    }
    low = h < 3.0f;
    on = 1;
    if (low) {
        up = (f32)fmod(h, 0.5) > 0.25f;
        if (!up) {
            on = 0;
        }
    }
    z = 0.0f;
    if (on) {
        z = -1000.0f * p->fogT - jump;
    }
    color = p->fogColor;
    lbl_8055F92D = SetFogEnabled(1);
    gSavedStuntFog.color = SetFogColor(color);
    GetFogRange(&gSavedStuntFog.a, &gSavedStuntFog.b, &gSavedStuntFog.c);
    SetBackgroundColor(z, 1000.0f + z, 1.0f);
}

void RestoreStuntFog(void) {
    SetFogColor(gSavedStuntFog.color);
    SetBackgroundColor(gSavedStuntFog.a, gSavedStuntFog.b, gSavedStuntFog.c);
    SetFogEnabled(lbl_8055F92D);
}

void fn_802AB9E0(f32 t) { SetParticleTimeStep(t); }

void fn_802AB9E4(void) { UpdateAllItems(); }

void InitUIStuntEmitters(void) {
    fn_8028DFFC();
    gStuntEmittersPtr = new ("uistuntpart") StuntEmitters;
    fn_8028E024();
}

void FreeUIStuntEmitters(void) {
    if (gStuntEmittersPtr) {
        delete gStuntEmittersPtr;
        gStuntEmittersPtr = 0;
    }
}

/* Helper name unproven. */
static inline RVec3 MtxEllipsePoint(const PlainValMatrix* m, f32 ang, f32 rx, f32 rz) {
    ValVec3 x = m->basis[0];
    ValVec3 z = m->basis[2];
    RVec3 pos = *(const RVec3*)&m->origin;
    TAddS(&pos, &pos, &x, rx * (f32)cos(ang));
    TAddS(&pos, &pos, &z, rz * (f32)sin(ang));
    return pos;
}

void EmitUIStuntSpin(const PlainValMatrix* m, const ValVec3* vel, f32 a, f32 b, f32 c) {
    f32 ang = EfxRandomFloat(-3.1415927f, 3.1415927f);
    RVec3 pos = MtxEllipsePoint(m, ang, a, b);
    TAddS(&pos, &pos, &m->basis[1], EfxRandomFloat(0.0f, 2.0f * c));
    EmitCopySpin(gStuntEmittersPtr->e0, pos, *vel, 1.0f);
}

void fn_802ABE50(void) { DrawParticleSystems(0); }

void fn_802ABE58(f32* t, f32* out, u32* color, f32 dt) {
    *color = FogColor();
    f32 h = 10.0f;
    if (lbl_8055F92C) {
        h = 10.0f;
    }
    if (*t > 0.5f) {
        *t = EfxRandomFloat(0.2f, 0.3f);
    } else {
        *t = *t + 0.25f * dt;
    }
    f32 jump = 0.0f;
    if (!NearZero(dt)) {
        jump = 500.0f * (int)EfxRandomFloat(0.0f, 1.0f);
    }
    int low = h < 3.0f;
    int on = 1;
    if (low) {
        int up = (f32)fmod(h, 0.5) > 0.25f;
        if (!up) {
            on = 0;
        }
    }
    f32 z = 0.0f;
    if (on) {
        z = -1000.0f * *t - jump;
    }
    *out = z;
}

void fn_802ABFF8(f32 z, u32 color) {
    lbl_8055F92D = SetFogEnabled(1);
    gSavedStuntFog.color = SetFogColor(color);
    GetFogRange(&gSavedStuntFog.a, &gSavedStuntFog.b, &gSavedStuntFog.c);
    SetBackgroundColor(z, 1000.0f + z, 1.0f);
}

void RestoreUIStuntFog(void) {
    SetFogColor(gSavedStuntFog.color);
    SetBackgroundColor(gSavedStuntFog.a, gSavedStuntFog.b, gSavedStuntFog.c);
    SetFogEnabled(lbl_8055F92D);
}

}  // extern "C"
