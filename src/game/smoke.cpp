// Car smoke (0x802888D8-0x8028A664): engine smoke by damage state, exhaust puffs from the
// exhaust parts, fire smoke and radiator steam, plus the shared small/large fire smoke
// emitters. Names are guesses apart from the allocation tags, emitter names and value keys.
// Managers: EngineSmokeMan, ExhaustSmokeMan, RadiatorSmokeMan, MiscSmokeMan. Talks to: efxman, partman.
#include <string.h>
#include "game/common.h"
#include "game/efxman.h"
#include "game/world.h"
#include "game/moduletag.h"
#include "game/partparams.h"
#include "game/plainvec.h"
#include "game/vecmatrix.h"
#include "macros.h"
#include <revolution/MTX.h>

struct SmokeCar {
    Vec axes[3];  // offset 0x0
    Vec pos;      // offset 0x24
    u8 pad30[0x34 - 0x30];
    Vec vel;  // offset 0x34
    u8 pad40[0x5C - 0x40];
    s32 state;  // offset 0x5C
};

struct SmokeEntry {
    SmokeCar* car;  // offset 0x0
    s32 index;      // offset 0x4
    f32 dist;       // offset 0x8
    u8 active;      // offset 0xC
};

// SmokePart: vecmatrix.h's VecMatrix.
struct SmokeModel {
    u8 pad0[0x24];
    s32 nParts;  // offset 0x24
};

#include "game/scolor.h"
#include "game/mathutil.h"
#include "game/tadds.h"
#include "game/tscale.h"
#include "game/vecmul.h"

class ValueNodeV {
public:
    virtual const char* GetName(void);
    virtual int Has(const char* key);
    virtual int GetPair(int index, const char** key, const char** value);
    virtual const char* GetValue(const char* key);
    virtual const char* GetString(const char* key, const char* def);
    virtual s32 GetIntValue(const char* key);
    virtual s32 GetInt(const char* key, s32 def);
    virtual f32 GetFloat(const char* key);
    virtual f32 GetFloat(const char* key, f32 def);
    virtual s32 GetBoolValue(const char* key);
    virtual int GetBool(const char* key, int def);
    virtual ValVec3 GetVec3(const char* key);
    virtual ValVec3 GetVec3Or(const char* key, ValVec3 def);
    virtual void Unk3C(void);
    virtual void Unk40(void);
    virtual void Unk44(void);
    virtual void Unk48(void);
    virtual void Unk4C(void);
    virtual void Unk50(void);
    virtual void Unk54(void);
    virtual void Unk58(void);
    virtual void Unk5C(void);
    virtual ValueNodeV* GetChild(int i);
};

extern "C" {
const SmokeCar* GetEfxCar(s32 i);
void RegisterEfxCallback(void (*cb)(const SmokeEntry* e, int n));
int CheckEffectKeyExists(SmokeModel* model, const char* name);
ValueNodeV* FindEffectNode(SmokeModel* model, const char* name);
ValVec3 GetEffectNodeVector(SmokeModel* model, const char* node, const char* key);
const VecMatrix* GetCarExhaustFrame(SmokeModel* model, int exhaust_index);
SmokeModel* GetEffectInfo(s32 i);
void* CreateParticleSystem(PartParams* params, const char* owner, const char* tex);
void DestroyParticleSystem(void* sys);
void EmitParticles(void* sys, const Vec* pos, const Vec* dir);
}

void* operator new(size_t size, const char* name);
void* operator new[](size_t size, const char* name);

extern f32 __float_epsilon[];  // FLT_EPSILON





class EngineSmokeMan {
public:
    EngineSmokeMan(void);
    ~EngineSmokeMan(void);
    void Update(int i, int state);
    void InitPos(void);
    void InitLight(void);
    void InitHeavy(void);
    void InitFire(void);

    ValVec3 pos[8];  // offset 0x0
    void* light;     // offset 0x60
    void* heavy;     // offset 0x64
    void* fire;      // offset 0x68
};

struct ExhaustState {
    f32 t;        // offset 0x0
    u32 idx;      // offset 0x4
    s32 count;    // offset 0x8
    f32 burst;    // offset 0xC
    s32 part;     // offset 0x10
};

class ExhaustSmokeMan {
public:
    ExhaustSmokeMan(void);
    ~ExhaustSmokeMan(void);
    void Reset(void);
    void Update(int i);
    void Clear(void);
    void InitLight(void);
    void InitDark(void);
    void Emit(void* emitter, int car, int part);

    ExhaustState cars[8];  // offset 0x0
    void* light;           // offset 0xA0
    void* dark;            // offset 0xA4
};

class MiscSmokeMan {
public:
    MiscSmokeMan(void);
    ~MiscSmokeMan(void);
    void InitSmall(void);
    void InitLarge(void);

    void* small;  // offset 0x0
    void* large;  // offset 0x4
};

struct RadiatorPoint {
    ValVec3 pos;  // offset 0x0
    ValVec3 dir;  // offset 0xC
};

struct RadiatorCar {
    RadiatorCar(void);
    RadiatorPoint pts[4];  // offset 0x0
    s32 count;             // offset 0x60
    RadiatorPoint* cur;    // offset 0x64
};

class RadiatorSmokeMan {
public:
    RadiatorSmokeMan(void);
    ~RadiatorSmokeMan(void);
    void Reset(void);
    void Update(int i, int state);
    void InitEmitter(void);
    void InitCars(void);
    void Emit(int i);

    RadiatorCar* cars;  // offset 0x0
    void* emitter;      // offset 0x4
};

EngineSmokeMan* gEngineSmokeManager;
ExhaustSmokeMan* gExhaustSmokeManager;
MiscSmokeMan* gMiscSmokeManager;
RadiatorSmokeMan* gRadiatorSmokeManager;
ValV3 lbl_804B3220(0.0f, 0.0f, 0.0f);
ValV3 lbl_804B322C(0.0f, 0.0f, 0.0f);

const char* gSmokeTextureName = "smoke.tex";

static const int gExhaustSmokeOrder[8] = {0, 7, 3, 2, 5, 4, 6, 1};

extern "C" {

void UpdateSmokeEffects(const SmokeEntry* car_entry, int n);

void InitializeSmokeSystems(void) {
    gEngineSmokeManager = new ("engine smoke man") EngineSmokeMan;
    gMiscSmokeManager = new ("misc smoke man") MiscSmokeMan;
    gExhaustSmokeManager = new ("exhaust smoke man") ExhaustSmokeMan;
    gRadiatorSmokeManager = new ("radiator smoke man") RadiatorSmokeMan;
    RegisterEfxCallback(UpdateSmokeEffects);
}

void CleanUpSmokeEffects(void) {
    delete gRadiatorSmokeManager;
    gRadiatorSmokeManager = 0;
    delete gMiscSmokeManager;
    gMiscSmokeManager = 0;
    delete gExhaustSmokeManager;
    gExhaustSmokeManager = 0;
    delete gEngineSmokeManager;
    gEngineSmokeManager = 0;
}

void ResetSmoke(void) {
    gExhaustSmokeManager->Reset();
    gRadiatorSmokeManager->Reset();
}

void DrawSmoke(int mode) {}

void UpdateSmoke(void) {
    if ((f32)__fabs(GetWorldFrameTime()) <= __float_epsilon[0]) {
        return;
    }
}

void SpawnLargeFireSmoke(const Vec* position, const Vec* velocity) { EmitParticles(gMiscSmokeManager->large, position, velocity); }

void SpawnSmallFireSmoke(const Vec* position, const Vec* velocity) { EmitParticles(gMiscSmokeManager->small, position, velocity); }

void fn_80288A70(const void*, const Vec*, f32) {}

void UpdateSmokeEffects(const SmokeEntry* car_entry, int n) {
    if ((f32)__fabs(GetWorldFrameTime()) <= __float_epsilon[0]) {
        return;
    }
    const SmokeEntry* p = car_entry;
    for (int i = 0; i < n; car_entry++, p++, i++) {
        if (p->active && p->dist < 10000.0f) {
            int state = p->car->state;
            gEngineSmokeManager->Update(car_entry->index, state);
            gExhaustSmokeManager->Update(car_entry->index);
            gRadiatorSmokeManager->Update(car_entry->index, state);
        }
    }
}

}  // extern "C"

EngineSmokeMan::EngineSmokeMan(void) {
    InitPos();
    InitLight();
    InitHeavy();
    InitFire();
}

EngineSmokeMan::~EngineSmokeMan(void) {
    DestroyParticleSystem(fire);
    DestroyParticleSystem(heavy);
    DestroyParticleSystem(light);
}

void EngineSmokeMan::Update(int i, int state) {
    if (state == 2) {
        const SmokeCar* c = GetEfxCar(i);
        Vec p;
        MulVec(&p, &pos[i], c->axes);
        p.x = p.x + c->pos.x;
        p.y = p.y + c->pos.y;
        p.z = p.z + c->pos.z;
        EmitParticles(light, &p, &c->vel);
    } else if (state == 6 || state == 7) {
        const SmokeCar* c = GetEfxCar(i);
        Vec p;
        MulVec(&p, &pos[i], c->axes);
        p.x = p.x + c->pos.x;
        p.y = p.y + c->pos.y;
        p.z = p.z + c->pos.z;
        EmitParticles(heavy, &p, &c->vel);
    } else if (state == 10 || state == 11) {
        const SmokeCar* c = GetEfxCar(i);
        Vec p;
        MulVec(&p, &pos[i], c->axes);
        p.x = p.x + c->pos.x;
        p.y = p.y + c->pos.y;
        p.z = p.z + c->pos.z;
        EmitParticles(fire, &p, &c->vel);
    }
}

void EngineSmokeMan::InitPos(void) {
    ValVec3* p = pos;
    for (int i = 0; i < GetEfxCarCount(); p++, i++) {
        SmokeModel* model = GetEffectInfo(i);
        if (CheckEffectKeyExists(model, "engine")) {
            *p = GetEffectNodeVector(model, "engine", "arm");
        } else {
            *(ValV3*)p = ValV3(0.0f, 2.0f, 0.0f);
        }
    }
}

void EngineSmokeMan::InitLight(void) {
    PartParams e;
    e.maxParticles = 0x60;
    e.maxLife = 1.5f;
    e.spewRate = 0.2f;
    e.type = 2;
    e.shading = 0.5f;
    e.priority = 5;
    e.spread = ValV3(0.9f, 0.9f, 0.9f);
    e.velScale = ValV3(1.0f, 1.0f, 1.0f);
    e.upKick = 0.0f;
    e.angSpread = 3.0f;
    e.gravity = -0.15f;
    e.drag = 1.0f;
    e.blueRamp = 0.8f;
    e.greenRamp = 0.8f;
    e.redRamp = 0.8f;
    e.blueConst = -0.1f;
    e.greenConst = -0.1f;
    e.redConst = -0.1f;
    e.alphaRamp = -0.4f;
    e.alphaConst = 0.4f;
    e.sizeRamp = 1.9f;
    e.sizeConst = 0.8f;
    e.angRamp = -0.5f;
    e.angConst = 1.0f;
    light = CreateParticleSystem(&e, "light engine smoke", gSmokeTextureName);
}

void EngineSmokeMan::InitHeavy(void) {
    PartParams e;
    e.maxParticles = 0xA0;
    e.maxLife = 1.5f;
    e.spewRate = 0.25f;
    e.type = 2;
    e.shading = 0.7f;
    e.priority = 5;
    e.spread = ValV3(0.65f, 0.65f, 0.65f);
    e.velScale = ValV3(1.2f, 1.2f, 1.2f);
    e.upKick = 0.75f;
    e.angSpread = 2.5f;
    e.gravity = -0.15f;
    e.drag = 0.1f;
    e.blueRamp = 0.1f;
    e.greenRamp = 0.1f;
    e.redRamp = 0.1f;
    e.blueConst = 0.2f;
    e.greenConst = 0.2f;
    e.redConst = 0.2f;
    e.alphaRamp = -0.9f;
    e.alphaConst = 0.9f;
    e.sizeRamp = 6.3f;
    e.sizeConst = 1.7f;
    e.angRamp = -0.75f;
    e.angConst = 1.0f;
    heavy = CreateParticleSystem(&e, "heavy engine smoke", gSmokeTextureName);
}

void EngineSmokeMan::InitFire(void) {
    PartParams e;
    e.maxParticles = 0x100;
    e.maxLife = 1.7f;
    e.spewRate = 0.4f;
    e.type = 2;
    e.shading = 0.98f;
    e.priority = 5;
    e.spread = ValV3(0.95f, 0.75f, 0.95f);
    e.velScale = ValV3(1.2f, 1.2f, 1.2f);
    e.upKick = 0.75f;
    e.angSpread = 2.5f;
    e.gravity = -0.1f;
    e.drag = 0.2f;
    e.blueRamp = 0.1f;
    e.greenRamp = 0.1f;
    e.redRamp = 0.1f;
    e.blueConst = 0.1f;
    e.greenConst = 0.1f;
    e.redConst = 0.1f;
    e.alphaRamp = -0.95f;
    e.alphaConst = 0.95f;
    e.sizeRamp = 7.0f;
    e.sizeConst = 2.3f;
    e.angRamp = -0.75f;
    e.angConst = 1.0f;
    fire = CreateParticleSystem(&e, "engine fire smoke", gSmokeTextureName);
}

ExhaustSmokeMan::ExhaustSmokeMan(void) {
    InitLight();
    InitDark();
    Reset();
}

ExhaustSmokeMan::~ExhaustSmokeMan(void) {
    DestroyParticleSystem(dark);
    DestroyParticleSystem(light);
}

void ExhaustSmokeMan::Reset(void) { Clear(); }

void ExhaustSmokeMan::Update(int i) {
    ExhaustState* s = &cars[i];
    if (s->count >= 1) {
        if (s->burst > 0.05f) {
            if (s->t >= 1.0f) {
                Emit(dark, i, s->part);
                s->t = s->t - 1.0f;
            }
            s->t += 0.25f * s->burst;
            s->burst *= 0.75f;
        } else {
            if (s->t >= 1.0f) {
                if (++s->idx >= 8) {
                    s->idx = 0;
                }
                Emit(light, i, gExhaustSmokeOrder[s->idx] % s->count);
                s->t = s->t - 1.0f;
            }
            s->t += 0.5f;
        }
    }
}

void ExhaustSmokeMan::Clear(void) {
    memset(cars, 0, sizeof(cars));
    ExhaustState* s = cars;
    for (int i = 0; i < GetEfxCarCount(); i++, s++) {
        s->count = GetEffectInfo(i)->nParts;
    }
}

void ExhaustSmokeMan::InitLight(void) {
    PartParams e;
    e.maxParticles = 0x80;
    e.maxLife = 0.2f;
    e.spewRate = 1.0f;
    e.type = 0;
    e.shading = 0.5f;
    e.priority = 6;
    e.spread = ValV3(0.25f, 0.25f, 0.25f);
    e.velScale = ValV3(1.0f, 1.0f, 1.0f);
    e.upKick = 0.0f;
    e.gravity = -0.1f;
    e.drag = 1.0f;
    e.blueRamp = -0.2f;
    e.greenRamp = -0.2f;
    e.redRamp = -0.2f;
    e.blueConst = 0.9f;
    e.greenConst = 0.9f;
    e.redConst = 0.9f;
    e.alphaRamp = -0.25f;
    e.alphaConst = 0.25f;
    e.sizeRamp = 0.4f;
    e.sizeConst = 0.1f;
    light = CreateParticleSystem(&e, "light exhaust", gSmokeTextureName);
}

void ExhaustSmokeMan::InitDark(void) {
    PartParams e;
    e.maxParticles = 0x60;
    e.maxLife = 1.75f;
    e.spewRate = 1.0f;
    e.type = 0;
    e.shading = 0.5f;
    e.priority = 6;
    e.spread = ValV3(0.25f, 0.25f, 0.25f);
    e.velScale = ValV3(1.0f, 1.0f, 1.0f);
    e.gravity = -0.1f;
    e.drag = 1.5f;
    e.greenConst = 0.15f;
    e.blueConst = 0.15f;
    e.redConst = 0.15f;
    e.blueRamp = 0.15f;
    e.greenRamp = 0.15f;
    e.redRamp = 0.15f;
    e.alphaRamp = -0.25f;
    e.alphaConst = 0.25f;
    e.sizeRamp = 1.5f;
    e.sizeConst = 0.15f;
    dark = CreateParticleSystem(&e, "dark exhaust", gSmokeTextureName);
}

void ExhaustSmokeMan::Emit(void* emitter, int car, int part) {
    const SmokeCar* smoke_car = GetEfxCar(car);
    const VecMatrix* exhaust_frame = GetCarExhaustFrame(GetEffectInfo(car), part);
    Vec p;
    Vec d;
    MulVec(&p, &exhaust_frame->origin, smoke_car->axes);
    p.x = p.x + smoke_car->pos.x;
    p.y = p.y + smoke_car->pos.y;
    p.z = p.z + smoke_car->pos.z;
    MulVec(&d, &exhaust_frame->basis[1], smoke_car->axes);
    TAddS(&d, &smoke_car->vel, &d, 1.75f);
    EmitParticles(emitter, &p, &d);
}

MiscSmokeMan::MiscSmokeMan(void) {
    InitSmall();
    InitLarge();
}

MiscSmokeMan::~MiscSmokeMan(void) {
    DestroyParticleSystem(large);
    DestroyParticleSystem(small);
}

void MiscSmokeMan::InitSmall(void) {
    PartParams e;
    e.maxParticles = 0x60;
    e.maxLife = 1.5f;
    e.spewRate = 0.15f;
    e.type = 0;
    e.shading = 0.5f;
    e.priority = 1;
    e.spread = ValV3(0.35f, 0.35f, 0.35f);
    e.velScale = ValV3(1.0f, 1.0f, 1.0f);
    e.upKick = 1.0f;
    e.angSpread = 3.0f;
    e.gravity = -0.15f;
    e.drag = 0.5f;
    e.blueRamp = 0.0f;
    e.greenRamp = 0.0f;
    e.redRamp = 0.0f;
    e.blueConst = 0.1f;
    e.greenConst = 0.1f;
    e.redConst = 0.1f;
    e.alphaRamp = -0.65f;
    e.alphaConst = 0.65f;
    e.sizeRamp = 2.0f;
    e.sizeConst = 0.75f;
    e.angRamp = -0.75f;
    e.angConst = 1.0f;
    small = CreateParticleSystem(&e, "small fire smoke", gSmokeTextureName);
}

void MiscSmokeMan::InitLarge(void) {
    PartParams e;
    e.maxParticles = 0x80;
    e.maxLife = 2.75f;
    e.spewRate = 0.1f;
    e.type = 0;
    e.shading = 0.5f;
    e.priority = 1;
    e.spread = ValV3(0.5f, 0.5f, 0.5f);
    e.velScale = ValV3(1.0f, 1.0f, 1.0f);
    e.upKick = 1.0f;
    e.angSpread = 3.0f;
    e.gravity = -0.15f;
    e.drag = 0.25f;
    e.blueRamp = 0.0f;
    e.greenRamp = 0.0f;
    e.redRamp = 0.0f;
    e.blueConst = 0.1f;
    e.greenConst = 0.1f;
    e.redConst = 0.1f;
    e.alphaRamp = -0.65f;
    e.alphaConst = 0.65f;
    e.sizeRamp = 4.0f;
    e.sizeConst = 3.0f;
    e.angRamp = -0.75f;
    e.angConst = 1.0f;
    large = CreateParticleSystem(&e, "large fire smoke", gSmokeTextureName);
}

RadiatorSmokeMan::RadiatorSmokeMan(void) {
    InitEmitter();
    InitCars();
    Reset();
}

RadiatorSmokeMan::~RadiatorSmokeMan(void) {
    delete[] cars;
    cars = 0;
    DestroyParticleSystem(emitter);
}

void RadiatorSmokeMan::Reset(void) {
    for (int i = 0; i < GetEfxCarCount(); i++) {
        cars[i].cur = 0;
    }
}

void RadiatorSmokeMan::Update(int i, int state) {
    RadiatorCar* c = &cars[i];
    if (state == 3 && !c->cur && c->count > 0) {
        c->cur = &c->pts[EfxRandomMod(c->count)];
        Emit(i);
    } else if (state != 3 && c->cur) {
        c->cur = 0;
    } else if (c->cur) {
        Emit(i);
    }
}

void RadiatorSmokeMan::InitEmitter(void) {
    PartParams e;
    e.maxParticles = 0x80;
    e.maxLife = 1.7f;
    e.spewRate = 0.4f;
    e.type = 2;
    e.shading = 0.5f;
    e.priority = 6;
    e.spread = ValV3(0.8f, 0.6f, 0.8f);
    e.velScale = ValV3(1.0f, 1.0f, 1.0f);
    e.upKick = 0.0f;
    e.angSpread = 5.0f;
    e.gravity = -0.05f;
    e.drag = 1.05f;
    e.blueRamp = 0.15f;
    e.greenRamp = 0.15f;
    e.redRamp = 0.15f;
    e.blueConst = 0.85f;
    e.greenConst = 0.85f;
    e.redConst = 0.85f;
    e.alphaRamp = -0.5f;
    e.alphaConst = 0.5f;
    e.sizeRamp = 2.5f;
    e.sizeConst = 0.25f;
    e.angRamp = -0.5f;
    e.angConst = 1.0f;
    emitter = CreateParticleSystem(&e, "radiator smoke", gSmokeTextureName);
}

void RadiatorSmokeMan::InitCars(void) {
    SmokeModel* model;
    cars = new ("smoke car tab") RadiatorCar[GetEfxCarCount()];
    for (int i = 0; i < GetEfxCarCount(); i++) {
        model = GetEffectInfo(i);
        RadiatorCar* c = &cars[i];
        if (CheckEffectKeyExists(model, "radiator")) {
            RadiatorPoint* p;
            ValueNodeV* node = FindEffectNode(model, "radiator");
            c->count = node->GetIntValue("count");
            p = c->pts;
            for (int k = 0; k < c->count; k++, p++) {
                ValueNodeV* sub = node->GetChild(k);
                p->pos = sub->GetVec3("arm");
                p->dir = sub->GetVec3("dir");
            }
        } else {
            c->count = 0;
        }
    }
}

RadiatorCar::RadiatorCar(void) {}

void RadiatorSmokeMan::Emit(int i) {
    const SmokeCar* c = GetEfxCar(i);
    const RadiatorPoint* pt = cars[i].cur;
    Vec p;
    Vec d;
    MulVec(&p, &pt->pos, c->axes);
    p.x = p.x + c->pos.x;
    p.y = p.y + c->pos.y;
    p.z = p.z + c->pos.z;
    TScale(&d, &pt->dir, 0.7f);
    MulVec(&d, &d, c->axes);
    d.x = d.x + c->vel.x;
    d.y = d.y + c->vel.y;
    d.z = d.z + c->vel.z;
    EmitParticles(emitter, &p, &d);
}
