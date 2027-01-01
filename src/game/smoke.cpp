// Truck exhaust, engine smoke and smoke from fires. Radiator steam never appears.
// 1. While world time advances, update each truck less than 100 units from a camera after view scaling.
//    If a view following a truck hides its body, that truck requests no new exhaust or engine smoke
//    in any view. Puffs already in the air keep aging.
// 2. A truck with exhaust pipes asks for a pale puff on its third eligible update and every other
//    update after that. A repeating pattern picks the pipe. Nothing starts the dark exhaust burst.
// 3. Engine heat above 62.5% calls for heavy smoke. Overheating takes priority and calls for
//    darker smoke. When the hood latch breaks, the collision can select heavy smoke or white radiator steam.
//    In the same physics step, the engine heat check replaces that choice before the smoke update.
//    Unused: radiator steam would come from one random vent until the damage state changed or the world reset.
//    The light engine smoke needs a progressive damage rule that none of the event types enables.
// 4. Fires request small or large puffs separately. The explosion smoke hook does nothing.
//    The particle manager decides whether to add each puff and handles drawing and aging.
//    A world reset restarts the exhaust pattern and clears vent choices and existing particles.
// Talks to: efxman, partman, world, fire and sparks.
#include "game/raceopts.h"
#include "game/mem.h"

struct EfxInfo;
#include "game/partsys.h"
#include <string.h>
#include "game/common.h"
#include "game/efxcar.h"
#include "game/efxman.h"
#include "game/world.h"
#include "game/moduletag.h"
#include "game/partparams.h"
#include "game/plainvec.h"
#include "macros.h"
#include <revolution/MTX.h>


#include "game/scolor.h"
#include "game/mathutil.h"
#include "game/vecmul.h"

#include "game/valtable.h"
#include "game/vec3_inl.h"
#include "game/smoke.h"








class EngineSmokeMan {
public:
    EngineSmokeMan(void);
    ~EngineSmokeMan(void);
    void Update(int i, int state);
    void InitPos(void);
    void InitLight(void);
    void InitHeavy(void);
    void InitFire(void);

    // Each car's engine position in car space ("engine" arm, else (0, 2, 0)).
    ValVec3 pos[8];  // offset 0x0
    // Unused: emitted only in damage state 2, which needs event flag 0x4000.
    PartSys* light;     // offset 0x60
    // Emitted in damage state 6 (engine heat over 0.625 sets it); nothing sets 7.
    PartSys* heavy;     // offset 0x64
    // Emitted in damage states 10 and 11: 10 while overheating; 11 needs event flag 0x4000.
    PartSys* fire;      // offset 0x68
};

// Per-car exhaust state: t counts up to 1 for the next puff, idx steps through gExhaustSmokeOrder, count is the car's
// exhaust parts, burst is a decaying amount and part is the exhaust part the dark puffs come from. Nothing sets burst
// or part after Clear zeroes them, so the dark puffs are never emitted.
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
    void Emit(PartSys* emitter, int car, int part);

    ExhaustState cars[kRaceCarSlots];  // offset 0x0
    PartSys* light;           // offset 0xA0
    // Never emitted: nothing gives a car a burst (see ExhaustState).
    PartSys* dark;            // offset 0xA4
};

class MiscSmokeMan {
public:
    MiscSmokeMan(void);
    ~MiscSmokeMan(void);
    void InitSmall(void);
    void InitLarge(void);

    // Unused: emitted only for obstacle torches (no track has one) and big ring fires (never made).
    PartSys* small;  // offset 0x0
    PartSys* large;  // offset 0x4
};

// A steam point on a car: position and direction in the car's frame.
struct RadiatorPoint {
    // The "arm" and "dir" of one child of the car's "radiator" effect node.
    ValVec3 pos;  // offset 0x0
    ValVec3 dir;  // offset 0xC
};

struct RadiatorCar {
    RadiatorCar(void);
    RadiatorPoint pts[4];  // offset 0x0
    // The "radiator" node's "count" (not checked against 4), 0 without the node.
    s32 count;             // offset 0x60
    // Reset clears the vent choice. Unused: only a request for radiator steam would select a vent at random.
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
    PartSys* emitter;      // offset 0x4
};

EngineSmokeMan* gEngineSmokeManager;
ExhaustSmokeMan* gExhaustSmokeManager;
MiscSmokeMan* gMiscSmokeManager;
RadiatorSmokeMan* gRadiatorSmokeManager;
ValV3 lbl_804B3220(0.0f, 0.0f, 0.0f);  // never used
ValV3 lbl_804B322C(0.0f, 0.0f, 0.0f);  // never used

const char* gSmokeTextureName = "smoke.tex";

static const int gExhaustSmokeOrder[8] = {0, 7, 3, 2, 5, 4, 6, 1};

void UpdateSmokeEffects(const EfxEntry* car_entry, int n);

// Creates the four smoke managers and hooks UpdateSmokeEffects into the effects update.
void InitializeSmokeSystems(void) {
    gEngineSmokeManager = new ("engine smoke man") EngineSmokeMan;
    gMiscSmokeManager = new ("misc smoke man") MiscSmokeMan;
    gExhaustSmokeManager = new ("exhaust smoke man") ExhaustSmokeMan;
    gRadiatorSmokeManager = new ("radiator smoke man") RadiatorSmokeMan;
    RegisterEfxCallback(UpdateSmokeEffects);
}

// Deletes the radiator, misc, exhaust and engine smoke managers, setting each pointer to 0.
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

// Clears exhaust state and reloads its counts, then clears each effects car's current radiator point.
void ResetSmoke(void) {
    gExhaustSmokeManager->Reset();
    gRadiatorSmokeManager->Reset();
}

// Does nothing.
void DrawSmoke(int mode) {}

// Only reads the frame time; the cars' smoke is updated by UpdateSmokeEffects, an effects callback.
void UpdateSmoke(void) {
    if (FAbs(GetWorldFrameTime()) <= FLT_EPSILON) {
        return;
    }
}

// Emits one particle of the shared large fire smoke at the position and velocity.
void SpawnLargeFireSmoke(const ValVec3* position, const ValVec3* velocity) {
    EmitParticles(gMiscSmokeManager->large, position, velocity);
}

// Same for the small fire smoke.
void SpawnSmallFireSmoke(const ValVec3* position, const ValVec3* velocity) {
    EmitParticles(gMiscSmokeManager->small, position, velocity);
}

// Does nothing.
void SpawnExplosionSmoke(const void*, const ValVec3*, f32) {}

// Check engine smoke, exhaust and radiator steam when world time changes and the nearest camera
// is less than 100 world units away after view scaling (10000 squared). Skip the truck if any view
// follows it but hides its body. The radiator check runs but never finds a request for steam.
void UpdateSmokeEffects(const EfxEntry* car_entry, int n) {
    if (FAbs(GetWorldFrameTime()) <= FLT_EPSILON) {
        return;
    }
    const EfxEntry* p = car_entry;
    for (int i = 0; i < n; car_entry++, p++, i++) {
        if (p->active && p->dist < 10000.0f) {
            int state = p->car->damage_state;
            gEngineSmokeManager->Update(car_entry->index, state);
            gExhaustSmokeManager->Update(car_entry->index);
            gRadiatorSmokeManager->Update(car_entry->index, state);
        }
    }
}

// Calls InitPos, InitLight, InitHeavy and InitFire to initialize emitter positions and the three smoke systems.
EngineSmokeMan::EngineSmokeMan(void) {
    InitPos();
    InitLight();
    InitHeavy();
    InitFire();
}

// Destroys the engine fire, heavy smoke and light smoke particle systems in that order.
EngineSmokeMan::~EngineSmokeMan(void) {
    DestroyParticleSystem(fire);
    DestroyParticleSystem(heavy);
    DestroyParticleSystem(light);
}

// Emits at the car's engine position: light smoke in state 2, heavy smoke in states 6
// and 7, fire smoke in states 10 and 11.
void EngineSmokeMan::Update(int i, int state) {
    if (state == 2) {
        const EfxCar* c = GetEfxCar(i);
        ValVec3 p;
        MulVecM(&p, &pos[i], &c->m.rot);
        AddVec3(&p, p, c->m.pos);
        EmitParticles(light, &p, &c->vel);
    } else if (state == 6 || state == 7) {
        const EfxCar* c = GetEfxCar(i);
        ValVec3 p;
        MulVecM(&p, &pos[i], &c->m.rot);
        AddVec3(&p, p, c->m.pos);
        EmitParticles(heavy, &p, &c->vel);
    } else if (state == 10 || state == 11) {
        const EfxCar* c = GetEfxCar(i);
        ValVec3 p;
        MulVecM(&p, &pos[i], &c->m.rot);
        AddVec3(&p, p, c->m.pos);
        EmitParticles(fire, &p, &c->vel);
    }
}

// Each car's engine position: the "engine" arm of its effect info, else (0, 2, 0).
void EngineSmokeMan::InitPos(void) {
    ValVec3* p = pos;
    for (int i = 0; i < GetEfxCarCount(); p++, i++) {
        EfxInfo* model = GetEffectInfo(i);
        if (CheckEffectKeyExists(model, "engine")) {
            *p = GetEffectNodeVector(model, "engine", "arm");
        } else {
            *p = ValV3(0.0f, 2.0f, 0.0f);
        }
    }
}

// Makes the "light engine smoke" particle system from smoke.tex: 96 particles living 1.5 s, alpha 0.4 fading out,
// brightening from black to grey 0.7 and growing. Update emits it in state 2.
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

// Makes the "heavy engine smoke" particle system from smoke.tex: 160 particles living 1.5 s, alpha 0.9 fading out,
// dark grey (0.2 to 0.3) and growing faster than the light smoke. Update emits it in states 6 and 7.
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

// Makes the "engine fire smoke" particle system from smoke.tex: 256 particles living 1.7 s, alpha 0.95 fading out,
// near black (0.1 to 0.2) and growing faster than the heavy smoke. Update emits it in states 10 and 11.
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

// Creates the light and dark exhaust systems, then resets the car records and reloads their counts.
ExhaustSmokeMan::ExhaustSmokeMan(void) {
    InitLight();
    InitDark();
    Reset();
}

// Destroys the dark exhaust particle system and then the light one.
ExhaustSmokeMan::~ExhaustSmokeMan(void) {
    DestroyParticleSystem(dark);
    DestroyParticleSystem(light);
}

// Clears exhaust state and restores each car's count from its effect data.
void ExhaustSmokeMan::Reset(void) { Clear(); }

// For a truck with pipes, the first two calls build up to one puff. Then request light smoke every other call,
// advancing through the eight entries in gExhaustSmokeOrder and wrapping the result to the pipe count.
// Unused: a burst would request dark smoke from one pipe only when a puff is due.
// Each burst update would reduce the burst strength by a quarter.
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

// Zeros all exhaust states, then sets count from GetEffectInfo for each car below GetEfxCarCount.
void ExhaustSmokeMan::Clear(void) {
    memset(cars, 0, sizeof(cars));
    ExhaustState* s = cars;
    for (int i = 0; i < GetEfxCarCount(); i++, s++) {
        s->count = GetEffectInfo(i)->n;
    }
}

// Makes the "light exhaust" particle system from smoke.tex: 128 particles living 0.2 s, alpha 0.25 fading out, pale
// grey (0.9 to 0.7) and growing a little. Update emits it from the exhaust parts in turn while there is no burst.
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

// Makes the "dark exhaust" particle system from smoke.tex: 96 particles living 1.75 s, alpha 0.25 fading out, dark grey
// (0.15 to 0.3) and growing. Update would emit it while a burst is above 0.05; none ever is.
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

// Emits at the exhaust part's position, rotated and offset by the car's pose (world space), with the car's
// velocity plus 1.75 along the part's y axis.
void ExhaustSmokeMan::Emit(PartSys* emitter, int car, int part) {
    const EfxCar* smoke_car = GetEfxCar(car);
    const ValMatrix* exhaust_frame = GetCarExhaustFrame(GetEffectInfo(car), part);
    ValVec3 p;
    ValVec3 d;
    MulVecM(&p, &exhaust_frame->pos, &smoke_car->m.rot);
    AddVec3(&p, p, smoke_car->m.pos);
    MulVecM(&d, &exhaust_frame->rot.y, &smoke_car->m.rot);
    AddScaledVec3(&d, smoke_car->vel, d, 1.75f);
    EmitParticles(emitter, &p, &d);
}

// Initializes the small smoke particle system before the large one.
MiscSmokeMan::MiscSmokeMan(void) {
    InitSmall();
    InitLarge();
}

// Destroys the large smoke particle system and then the small one.
MiscSmokeMan::~MiscSmokeMan(void) {
    DestroyParticleSystem(large);
    DestroyParticleSystem(small);
}

// Makes the "small fire smoke" particle system from smoke.tex: 96 particles living 1.5 s, alpha 0.65 fading out, dark
// grey 0.1 and growing; SpawnSmallFireSmoke emits it.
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

// Makes the "large fire smoke" particle system from smoke.tex: 128 particles living 2.75 s, alpha 0.65 fading out,
// dark grey 0.1, starting larger and growing faster than the small one; SpawnLargeFireSmoke emits it.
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

// Creates the radiator smoke emitter, initializes each car's smoke points and clears the current point selections.
RadiatorSmokeMan::RadiatorSmokeMan(void) {
    InitEmitter();
    InitCars();
    Reset();
}

// Deletes the radiator car array, clears its pointer and destroys the smoke emitter.
RadiatorSmokeMan::~RadiatorSmokeMan(void) {
    delete[] cars;
    cars = 0;
    DestroyParticleSystem(emitter);
}

// Clears each effects car's current radiator smoke point without discarding the available points.
void RadiatorSmokeMan::Reset(void) {
    for (int i = 0; i < GetEfxCarCount(); i++) {
        cars[i].cur = 0;
    }
}

// Runs but does nothing: the truck never reports radiator damage to the smoke update.
// If the truck reported radiator damage (state 3) and had vents, the game would pick one at random
// and request steam there until an update saw a different state or a reset cleared the choice.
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

// Makes the "radiator smoke" particle system from smoke.tex: 128 particles living 1.7 s, alpha 0.5 fading out, white
// (0.85 to 1) and growing. The game creates this system but never sends any steam from it.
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

// Reads each car's "radiator" points (count, then arm and dir of each); a car without the key has none.
void RadiatorSmokeMan::InitCars(void) {
    EfxInfo* model;
    cars = new ("smoke car tab") RadiatorCar[GetEfxCarCount()];
    for (int i = 0; i < GetEfxCarCount(); i++) {
        model = GetEffectInfo(i);
        RadiatorCar* c = &cars[i];
        if (CheckEffectKeyExists(model, "radiator")) {
            RadiatorPoint* p;
            ValueNode* node = FindEffectNode(model, "radiator");
            c->count = node->GetIntValue("count");
            p = c->pts;
            for (int k = 0; k < c->count; k++, p++) {
                ValueNode* sub = node->GetChildAt(k);
                p->pos = sub->GetVec3("arm");
                p->dir = sub->GetVec3("dir");
            }
        } else {
            c->count = 0;
        }
    }
}

// Leaves each car's radiator points for InitCars to fill from the radiator effect, with count zero if absent.
RadiatorCar::RadiatorCar(void) {}

// Unused: would request steam at the chosen vent, adding 0.7 times the vent's direction to the truck's velocity.
void RadiatorSmokeMan::Emit(int i) {
    const EfxCar* c = GetEfxCar(i);
    const RadiatorPoint* pt = cars[i].cur;
    ValVec3 p;
    ValVec3 d;
    MulVecM(&p, &pt->pos, &c->m.rot);
    AddVec3(&p, p, c->m.pos);
    ScaleVector(&d, pt->dir, 0.7f);
    MulVecM(&d, &d, &c->m.rot);
    AddVec3(&d, d, c->vel);
    EmitParticles(emitter, &p, &d);
}
