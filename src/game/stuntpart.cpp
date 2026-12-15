// Stunt car effects (0x802A9F30-0x802AC0E8): the air-stream trails behind a car doing a stunt,
// re-entry puffs, the invincible-car sparks and the stunt fog colour, plus the menu copies of
// the emitter setup. Names are guesses apart from the allocation tags and file names.
// Registers world event handlers. Talks to: efxman, partman, event, mrender, world.
#include "game/common.h"
#include "game/efxman.h"
#include "game/efxcar.h"
#include "game/random.h"
#include "game/vidsetup.h"
#include "game/world.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/partparams.h"
#include "game/raceopts.h"
#include "game/plainvec.h"
#include "macros.h"
#include <revolution/MTX.h>
#include <math.h>



#include "game/scolor.h"
#include "game/mathutil.h"
#include "game/vecmul.h"
#include "game/tscale.h"
#include "game/rvec.h"
#include "game/tadds.h"
#include "game/round.h"
#include "game/nearzero.h"
#include "game/eventtype.h"

extern "C" {
s32 GetCarSecondLodModel(void* model);
void RegisterEventHandler(int (*h)(const void* ev), u8 type);
void EventUnInstallHandler(int (*h)(const void* ev));

void BeginMenuParticles(void);
void SortPartSystems(void);
void SetParticleTimeStep(f32 time);
void UpdateAllItems(void);
void DrawParticleSystems(int a);
void* CreateParticleSystem(PartParams* params, const char* owner, const char* tex);
void DestroyParticleSystem(void* sys);
void EmitParticles(void* sys, const ValVec3* pos, const ValVec3* dir);
void EmitParticleTrail(void* sys, const ValVec3* pos, const ValVec3* dir, f32 angVel);
// The stunt effects hand the emitters copies of the position and velocity (the Wii passes them as
// by-value aggregates); partman takes const pointers.
static inline void EmitCopy(void* emitter, ValVec3 position, ValVec3 velocity) { EmitParticles(emitter, &position, &velocity); }
static inline void EmitCopySpin(void* emitter, ValVec3 position, ValVec3 velocity, f32 spin) { EmitParticleTrail(emitter, &position, &velocity, spin); }
void GetFogRange(f32* a, f32* b, f32* c);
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
    // Inline boundary supported by MWCC stack allocation: outer-constructor controls
    // reproduce the two descriptor blocks and four vector slots; all 73 changed
    // stack-offset words per caller replay exactly. Six natural helper-free forms miss.
    // Evidence: handoff/dossier/codex_2026-12-11/REPORT_D.md (stuntpart 120).
    // Original helper structure and name unconfirmed.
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

StuntEmitters* gStuntEmittersPtr;
StuntPart* gStuntParts;
bool gStuntForceFogHeight;
u8 gSavedStuntFogEnabled;
SavedFog gSavedStuntFog;

s32 gStuntAirstreamTexture = -2;  // trail texture
s32 gStuntEntryPuffTexture = -2;  // spark texture
f32 gStuntTrailStepScale = 1.0f / 7.0f;
f32 gStuntTrailAlpha = 0.8f;
s32 gStuntTrailRed = 150;
s32 gStuntTrailBlue = 255;
s32 gStuntTrailGreen = 150;

extern "C" {

int HandleStuntPowerEvent(const void* ev) {
    const StuntPowerEv* event = (const StuntPowerEv*)ev;
    gStuntParts[event->index].trig = 1;
    gStuntParts[event->index].power = event->power;
    gStuntParts[event->index].hold = event->hold;
    return 0xC;
}

int StuntReentryHandler(const void* ev) {
    gStuntParts[*(const s32*)ev].reentry = 1;
    return 4;
}

int HandleStuntSparkEvent(const void* ev) {
    const StuntSparkEv* event = (const StuntSparkEv*)ev;
    gStuntParts[event->index].spark = 1;
    gStuntParts[event->index].sparkFlip = event->flip;
    return 8;
}

void ResetStuntPartData(StuntPart* stunt_part) {
    for (int i = 0; i < 16; i++) {
        stunt_part->pts[i].x = 0.0f;
        stunt_part->pts[i].y = 0.0f;
        stunt_part->pts[i].z = 0.0f;
    }
    stunt_part->phase = 0.0f;
    stunt_part->trig = 0;
    stunt_part->alpha = 0.0f;
    stunt_part->grow = 0.0f;
    stunt_part->facing = 0.0f;
    stunt_part->power = 0.0f;
    stunt_part->hold = 0.0f;
}

void InitStuntPart(StuntPart* stunt_part) {
    stunt_part->reentry = 0;
    stunt_part->reentryAmt = 0.0f;
    stunt_part->fogT = 0.5f;
    stunt_part->fogColor = -1;
}

void ClearStuntSparks(StuntPart* stunt_part) {
    stunt_part->spark = 0;
    stunt_part->sparkAmt = 0.0f;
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
extern "C" {

/* Helper unproven: a function retail compiled here and the linker stripped (nothing calls it). It is known only by
   its constants: -1, 1, 3, 2 enter the pool between InitStuntPart and UpdateStuntTrail, and 3 is not read by UpdateStuntTrail.
   The body (clamp to -1..1, then the 3 - 2t smoothing) is a guess that creates them in that order. */
static f32 Smooth(f32 t) {
    t = MIN(MAX(t, -1.0f), 1.0f);
    return t * t * (3.0f - 2.0f * t);
}


void UpdateStuntTrail(StuntPart* stunt_part, const EfxCar* car, f32 dt) {
    stunt_part->phase = fmod(stunt_part->phase + 8.0f * dt, 1.0);
    if (stunt_part->power >= 0.35f && !stunt_part->hold && stunt_part->trig) {
        stunt_part->trig = 0;
        f32 growth = MIN(stunt_part->grow + 2.0f * dt, 1.0f);
        stunt_part->grow = growth;
        stunt_part->alpha = LerpRange(0.35f, 1.0f, 0.0f, stunt_part->grow, stunt_part->power);
    } else {
        stunt_part->grow = MAX(stunt_part->grow - 5.0f * dt, 0.0f);
        stunt_part->alpha = MAX(stunt_part->alpha - 5.0f * dt, 0.0f);
    }
    if (car->wheels[2].b30) {
        stunt_part->alpha = 0.0f;
    }
    if (car->flags & 8) {
        stunt_part->alpha = 0.0f;
    }
    if (stunt_part->alpha >= 0.01f) {
        Vec w[2];
        Vec s[2];
        Vec n;
        Vec c;
        Vec sum;
        SetVec(&w[0], car->wheels[1].pos.x, 0.0f, car->wheels[1].pos.z);
        SetVec(&w[1], car->wheels[3].pos.x, 0.0f, car->wheels[3].pos.z);
        MulVecM(&w[0], &w[0], &car->m.basis);
        MulVecM(&w[1], &w[1], &car->m.basis);
        ProjectVectorOntoPlane(&n, &car->dir, &car->m.basis.x, &car->m.basis.z);
        if (PSVECDotProduct(&n, &n) > 0.1f * 0.1f) {
            PSVECNormalize(&n, &n);
            f32 facing = PSVECDotProduct(&n, &car->m.basis.z);
            stunt_part->facing = MAX(0.0f, facing);
            f32 best = -9999.9f;
            PSVECCrossProduct(&n, &car->m.basis.y, &c);
            for (u32 j = 0; j < 2; j++) {
                f32 m = PSVECMag(&w[j]);
                f32 d = (f32)__fabs(PSVECDotProduct(&c, &w[j]) / m);
                if (d > best) {
                    best = d;
                    s[0] = w[j];
                    TScale(&s[1], &w[j], -1.0f);
                }
            }
            stunt_part->pts[0].x = s[0].x + car->m.origin.x;
            stunt_part->pts[0].y = s[0].y + car->m.origin.y;
            stunt_part->pts[0].z = s[0].z + car->m.origin.z;
            stunt_part->pts[1].x = s[1].x + car->m.origin.x;
            stunt_part->pts[1].y = s[1].y + car->m.origin.y;
            stunt_part->pts[1].z = s[1].z + car->m.origin.z;
            const f32 stepTime = (f32)AbsD(dt);
            for (int i = 1; i < 8; i++) {
                Vec a = car->dir;
                f32 t = i / 8.0f;
                Vec b = n;
                f32 m = -PSVECMag(&car->vel);
                f32 unitWeight = 1.0f;
                f32 k = m * gStuntTrailStepScale;
                f32 spinScale = t * k * unitWeight;
                f32 normalScale = (1.0f - t) * k * unitWeight;
                TScale(&a, &a, spinScale);
                TScale(&b, &b, normalScale);
                sum.x = b.x + a.x;
                sum.y = b.y + a.y;
                sum.z = b.z + a.z;
                TAddS(&stunt_part->pts[i * 2], &stunt_part->pts[i * 2 - 2], &sum, 0.125f);
                TAddS(&stunt_part->pts[i * 2 + 1], &stunt_part->pts[i * 2 - 1], &sum, 0.125f);
                if (!(stepTime <= __float_epsilon[0]) && EfxRandomFloat(0.0f, 1.0f) < stunt_part->alpha * stunt_part->facing &&
                    EfxRandomFloat(0.0f, 1.0f) > t) {
                    f32 r = EfxRandomFloat(0.25f, 0.75f);
                    ValVec3 q;
                    SetVec(&q, Lerp(stunt_part->pts[i * 2].x, stunt_part->pts[i * 2 + 1].x, r), Lerp(stunt_part->pts[i * 2].y, stunt_part->pts[i * 2 + 1].y, r), Lerp(stunt_part->pts[i * 2].z, stunt_part->pts[i * 2 + 1].z, r));
                    TAddS(&q, &q, &car->m.basis.y, -1.0f);
                    EmitCopy(gStuntEmittersPtr->e1, q, car->vel);
                }
            }
        } else {
            stunt_part->facing = 0.0f;
        }
    }
}

/* Helper name unproven. */
static inline RVec3 CarEllipsePoint(const EfxCar* car, f32 ang, f32 rx, f32 rz) {
    Vec x = car->m.basis.x;
    Vec z = car->m.basis.z;
    RVec3 pos = car->m.origin;
    TAddS(&pos, &pos, &x, rx * (f32)cos(ang));
    TAddS(&pos, &pos, &z, rz * (f32)sin(ang));
    return pos;
}

void UpdateStuntReentry(StuntPart* stunt_part, const EfxCar* car, f32 dt) {
    f32 hx = 0.5f * stunt_part->sizeX;
    f32 hz = 0.5f * stunt_part->sizeZ;
    f32 hy = 0.5f * stunt_part->sizeY;
    if (stunt_part->reentry) {
        stunt_part->reentry = 0;
        stunt_part->reentryAmt = MIN(stunt_part->reentryAmt + 8.0f * dt, 1.0f);
    } else {
        stunt_part->reentryAmt = MAX(stunt_part->reentryAmt - 8.0f * dt, 0.0f);
    }
    if ((f32)__fabs(dt) <= __float_epsilon[0]) {
        return;
    }
    if (EfxRandomFloat(0.0f, 1.0f) < stunt_part->reentryAmt) {
        f32 ang = EfxRandomFloat(-3.1415927f, 3.1415927f);
        RVec3 pos = CarEllipsePoint(car, ang, hx, hz);
        TAddS(&pos, &pos, &car->m.basis.y, EfxRandomFloat(0.0f, 2.0f * hy));
        ValVec3 vel = car->vel;
        if (car->height >= 1.5f - __float_epsilon[0]) {
            EmitCopySpin(gStuntEmittersPtr->e0, pos, vel, 1.0f);
        }
    }
}

void UpdateSparkAmount(StuntPart* stunt_part, const EfxCar* car, f32 dt) {
    GetViewTargetCar(0);
    if (stunt_part->spark) {
        stunt_part->spark = 0;
        stunt_part->sparkAmt = MIN(stunt_part->sparkAmt + 2.0f * dt, 1.0f);
    } else if (car->wheels[2].b30) {
        stunt_part->sparkAmt = 0.0f;
    } else {
        stunt_part->sparkAmt = MAX(stunt_part->sparkAmt - 2.0f * dt, 0.0f);
    }
    if (car->flags & 8) {
        stunt_part->sparkAmt = 0.0f;
    }
}

void DrawStuntTrail(void* cam, StuntPart* stunt_part, const EfxCar* car) {
    BeginTexturedDrawWorld(gStuntAirstreamTexture);
    GetViewCar(-1);
    if (stunt_part->alpha > 0.01f) {
        BeginStripDraw(16);
        f32 phase = stunt_part->phase;
        for (int i = 0; i < 16; i++) {
            Vec v;
            v.x = stunt_part->pts[i].x;
            v.y = stunt_part->pts[i].y;
            v.z = stunt_part->pts[i].z;
            int k = 0;
            if (i > 1) {
                k = (16 - (i + 1)) / 2;
            }
            f32 f = k / 8.0f;
            u8 r = gStuntTrailRed;
            u8 g = gStuntTrailGreen;
            u8 b = gStuntTrailBlue;
            u32 color = ARGB(Round(gStuntTrailAlpha * (f * (255.0f * (stunt_part->alpha * stunt_part->facing)))), r, g, b);
            AddStripDrawVertex(v.x, v.y, v.z, (i % 2) ? 0.0f : 1.0f, phase - f, color, 1);
        }
        EndStripDraw();
    }
    EndTexturedDraw();
}

void fn_802AAF00(void* cam, StuntPart* p, const EfxCar* car) {}

void DrawStuntSparks(void* cam, const StuntPart* stunt_part, const EfxCar* car) {
    PlainValMatrix m = *(const PlainValMatrix*)car;
    if (stunt_part->sparkAmt > 0.001f) {
        BeginTexturedDrawWorld(gStuntEntryPuffTexture);
        for (int k = 0; k < 2; k++) {
            BeginStripDraw(10);
            for (int j = 0; j < 5; j++) {
                f32 fj = j;
                f32 ang = 1.5707964f + 1.75f * ((fj - 1.0f) / 5.0f) + (k ? 3.1415927f : 0.0f);
                if (stunt_part->sparkFlip) {
                    ang *= -1.0f;
                }
                f32 cx = stunt_part->sizeZ * (f32)cos(ang) / 2.0f;
                f32 sz = stunt_part->sizeZ * (f32)sin(ang) / 2.0f;
                Vec v[2];
                for (int i = 0; i < 2; i++) {
                    v[i].x = m.origin.x + m.basis.x.x * cx;
                    v[i].y = m.origin.y + m.basis.x.y * cx;
                    v[i].z = m.origin.z + m.basis.x.z * cx;
                    v[i].x = v[i].x + m.basis.z.x * sz;
                    v[i].y = v[i].y + m.basis.z.y * sz;
                    v[i].z = v[i].z + m.basis.z.z * sz;
                    f32 h = i ? stunt_part->sizeY / 2.0f - 0.4f : 0.4f + stunt_part->sizeY / 2.0f;
                    TAddS(&v[i], &v[i], &m.basis.y, h);
                    u32 color = Round(255.0f * stunt_part->sparkAmt) << 24 | 0xFFFFFF;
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
    gStuntForceFogHeight = GetWorldRaceOpts()->type == kEventCrush;
}

}  // extern "C"

StuntPart::StuntPart(void) {}

extern "C" {

void FreeStuntParts(void) {
    gStuntForceFogHeight = 0;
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
        const EfxCar* car = GetEfxCar(i);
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
        const EfxCar* car = GetEfxCar(i);
        StuntPart* p = &gStuntParts[i];
        DrawStuntTrail(cam, p, car);
        fn_802AAF00(cam, p, car);
        DrawStuntSparks(cam, p, car);
    }
}



void ApplyStuntFog(int idx) {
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
    const EfxCar* car;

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
    if (gStuntForceFogHeight) {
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
    gSavedStuntFogEnabled = SetFogEnabled(1);
    gSavedStuntFog.color = SetFogColor(color);
    GetFogRange(&gSavedStuntFog.a, &gSavedStuntFog.b, &gSavedStuntFog.c);
    StoreAndSetFogRange(z, 1000.0f + z, 1.0f);
}

void RestoreStuntFog(void) {
    SetFogColor(gSavedStuntFog.color);
    StoreAndSetFogRange(gSavedStuntFog.a, gSavedStuntFog.b, gSavedStuntFog.c);
    SetFogEnabled(gSavedStuntFogEnabled);
}

void SetMenuParticleTimeStep(f32 t) { SetParticleTimeStep(t); }

void UpdateMenuParticles(void) { UpdateAllItems(); }

void InitUIStuntEmitters(void) {
    BeginMenuParticles();
    gStuntEmittersPtr = new ("uistuntpart") StuntEmitters;
    SortPartSystems();
}

void FreeUIStuntEmitters(void) {
    if (gStuntEmittersPtr) {
        delete gStuntEmittersPtr;
        gStuntEmittersPtr = 0;
    }
}

/* Helper name unproven. */
static inline RVec3 MtxEllipsePoint(const PlainValMatrix* m, f32 ang, f32 rx, f32 rz) {
    ValVec3 x = m->basis.x;
    ValVec3 z = m->basis.z;
    RVec3 pos = m->origin;
    TAddS(&pos, &pos, &x, rx * (f32)cos(ang));
    TAddS(&pos, &pos, &z, rz * (f32)sin(ang));
    return pos;
}

void EmitUIStuntSpin(const PlainValMatrix* frame, const ValVec3* vel, f32 radius_x, f32 radius_z, f32 half_height) {
    f32 ang = EfxRandomFloat(-3.1415927f, 3.1415927f);
    RVec3 pos = MtxEllipsePoint(frame, ang, radius_x, radius_z);
    TAddS(&pos, &pos, &frame->basis.y, EfxRandomFloat(0.0f, 2.0f * half_height));
    EmitCopySpin(gStuntEmittersPtr->e0, pos, *vel, 1.0f);
}

void DrawMenuParticles(void) { DrawParticleSystems(0); }

void UpdateMenuStuntFloorEffect(f32* t, f32* out, u32* color, f32 dt) {
    *color = (ARGB(0xFF, RandomIntInRange(0, 240, 255), RandomIntInRange(0, 250, 255), RandomIntInRange(0, 140, 255)));
    f32 h = 10.0f;
    if (gStuntForceFogHeight) {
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

void SetStuntFog(f32 z, u32 color) {
    gSavedStuntFogEnabled = SetFogEnabled(1);
    gSavedStuntFog.color = SetFogColor(color);
    GetFogRange(&gSavedStuntFog.a, &gSavedStuntFog.b, &gSavedStuntFog.c);
    StoreAndSetFogRange(z, 1000.0f + z, 1.0f);
}

void RestoreUIStuntFog(void) {
    SetFogColor(gSavedStuntFog.color);
    StoreAndSetFogRange(gSavedStuntFog.a, gSavedStuntFog.b, gSavedStuntFog.c);
    SetFogEnabled(gSavedStuntFogEnabled);
}

}  // extern "C"
