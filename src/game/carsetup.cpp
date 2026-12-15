// Car setup (0x80279CE4-0x8027AA08): a car's physical parameters from its .car/physics.val
// (chassis, transmission, engine and the four wheels' suspension, converted from US units to
// metric), plus a table of named tweak multipliers applied on top. Names are guesses apart from
// the keys and messages.
// Talks to: carbody (the consumer), valtable.
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/units.h"
#include "game/wheelsetup.h"
#include "game/strcopy.h"



static inline void WheelDefaults(WheelSetup* w, int front) {
    w->rideHeight = In(5.0f);
    w->spring = front ? Lbf(400.0f) / 0.0254f : Lbf(250.0f) / 0.0254f;
    f32 reb;
    f32 bmp = Lbf(130.0f) / 0.305f;
    reb = Lbf(420.0f) / 0.305f;
    w->bump = bmp;
    w->rebound = reb;
    w->bumpstopHeight = In(11.0f);
    w->bumpstopRate = Lbf(600.0f) / 0.0254f;
    w->contact_stiffness = Lbf(2000.0f) / 0.0254f;
    w->contact_damping = 8754.098f;
    w->radius = In(14.0f);
}

#include "game/carsetup.h"
#include "game/mathutil.h"
#include "game/tscale.h"

struct TweakMul {
    f32 mass;     // offset 0x0
    f32 inertia;  // offset 0x4
    f32 engine;   // offset 0x8
    f32 drive;    // offset 0xC
    f32 bump;     // offset 0x10
    f32 rebound;  // offset 0x14
    f32 spring;   // offset 0x18
    f32 grip;     // offset 0x1C
    f32 slip;     // offset 0x20
};

// Unit-local (port ODR: other units define a different Tweak).
namespace {
struct Tweak {
    char name[0x20];  // offset 0x0
    TweakMul mul;     // offset 0x20
};
}  // namespace

Tweak gCarTweaks[32];

extern "C" {

void ResetTweakMultipliers(TweakMul* m);

void ClearCarTweaks(void) {
    for (int i = 0; i < 32; i++) {
        memset(&gCarTweaks[i], 0, sizeof(Tweak));
    }
}

void CarSetupEnd(void) {}

void InitializeVehiclePhysicsParams(CarSetup* s) {
    memset(s, 0, sizeof(CarSetup));
    s->mass = Lb(3250.0f);
    s->mx = 64000.0f * (0.4545f * 0.305f * 0.305f);
    s->mz = 10000.0f * (0.4545f * 0.305f * 0.305f);
    s->my = 64000.0f * (0.4545f * 0.305f * 0.305f);
    s->ftrack = In(60.0f);
    s->rtrack = In(60.0f);
    s->wheelbase = In(108.0f);
    s->balance = 0.5f;
    s->torqueBalance = 1.0f;
    s->finalDrive = 4.0f;
    s->numGears = 4;
    s->gears[0] = 3.8f;
    s->gears[1] = 2.2f;
    s->gears[2] = 1.65f;
    s->gears[3] = 1.15f;
    s->collideCmHeight = In(10.0f);
    s->cmHeight = In(10.0f);
    s->airDrag = Ft(Ft(6.0f));
    s->fsway = Lbf(120.0f) / 0.0254f;
    s->rsway = Lbf(60.0f) / 0.0254f;
    s->torqueMax = Ft(Lbf(250.0f));
    s->powerMax = Hp(300.0f);
    s->torqueRpm = 4800.0f;
    s->powerRpm = 8000.0f;
    s->redline = 6000.0f;
    s->idleSpeed = 1000.0f;
    s->drag = 0.21601303f;
    s->ebHeat = 1.0f;
    s->ebStrength = 1.0f;
    s->jbTime = 1.0f;
    // wheels 0/1 front, 2/3 rear
    for (int i = 0; i < 4; i++) {
        WheelDefaults(&s->wheels[i], (i & 2) == 0);
    }
    s->grip = 1.0f;
    s->slip = 1.0f;
    s->loadFactor = 1.0f;
    s->front_brake_bias = 0.7f;
    s->brake = Ft(Lbf(2000.0f));
    s->speedSteering = 1.0f;
    s->wheelLock = DegToRad(30.0f);
}

void LoadCarChassisParams(CarSetup* s, ValueTable* table) {
    InitializeVehiclePhysicsParams(s);
    ValueNode* node = table->FindChild("Chassis");
    s->mass = Lb(node->GetFloat("mass"));
    s->mx = Ft(Ft(Lb(node->GetFloat("mx"))));
    s->my = Ft(Ft(Lb(node->GetFloat("my"))));
    s->mz = Ft(Ft(Lb(node->GetFloat("mz"))));
    s->wheelbase = In(node->GetFloat("wheelbase"));
    s->ftrack = In(node->GetFloat("ftrack"));
    s->rtrack = In(node->GetFloat("rtrack"));
    s->balance = 0.5f;
    s->cmHeight = In(node->GetFloat("cm_height"));
    s->collideCmHeight = In(node->GetFloat("collide_cm_height", 29.999998f));
    f32 drag = node->GetFloat("air_drag", 6.0f);
    drag *= 0.305f * 0.305f;
    s->airDrag = drag;

    ValueNode* transmission = table->FindChild("Transmission");
    s->torqueBalance = transmission->GetFloat("torque_balance");
    s->numGears = transmission->GetIntValue("num_gears");
    for (int i = 0; i < s->numGears; i++) {
        char key[0x20];
        sprintf(key, "g%d", i + 1);
        s->gears[i] = transmission->GetFloat(key);
    }

    ValueNode* engine = table->FindChild("EngineNormal");
    s->torqueMax = Ft(Lbf(engine->GetFloat("torque_max")));
    s->torqueRpm = engine->GetFloat("torque_rpm");
    s->powerMax = Hp(engine->GetFloat("power_max"));
    s->powerRpm = engine->GetFloat("power_rpm");
    s->drag = Ft(Lbf(engine->GetFloat("drag")));
    s->idleSpeed = engine->GetFloat("idle_speed");
    s->redline = engine->GetFloat("redline");
    s->ebHeat = engine->GetFloat("eb_heat_factor", 1.0f);
    s->ebStrength = engine->GetFloat("eb_strength_factor", 1.0f);
    s->jbTime = engine->GetFloat("jb_time_factor", 1.0f);

    s->grip = 1.5f * MaxF(MinF(1.2f, node->GetFloat("grip", 1.1f)), 0.05f);
    s->slip = 2.0f * node->GetFloat("slip", 1.0f);
    s->loadFactor = node->GetFloat("load_factor", 1.0f);
    s->brake *= node->GetFloat("brake_factor", 1.0f);
    s->fsway = Lbf(node->GetFloat("fsway", 120.0f)) / 0.0254f;
    s->rsway = Lbf(node->GetFloat("rsway", 60.0f)) / 0.0254f;
    f32 ride = In(node->GetFloat("ride_height", 5.0f));
    s->modelOffset.Set(0.0f, -s->collideCmHeight, -(s->balance - 0.5f) * s->wheelbase);
    if (node->Has("model_offset")) {
        const ValVec3& model_offset = node->GetVec3("model_offset");
        TAddSTo(&s->modelOffset, &model_offset, 0.0254f);
    }

    table->FindChild("Front");
    table->FindChild("Rear");
    for (int i = 0; i < 4; i++) {
        WheelSetup* w = &s->wheels[i];
        int front = i == 0 || i == 1;
        f32 spring = node->GetFloat("spring_factor", 1.0f);
        f32 shock = node->GetFloat("shock_factor", spring);
        f32 bump = node->GetFloat("bump_factor", shock);
        f32 rebound = node->GetFloat("rebound_factor", shock);
        rebound = node->GetFloat(front ? "frebound_factor" : "rrebound_factor", rebound);
        w->radius = 2.0f;
        w->spring *= spring;
        w->bump *= bump;
        w->rebound *= rebound;
        w->rideHeight = ride;
        w->bumpstopHeight = In(node->GetFloat("bumpstop_height", 11.0f));
        w->bumpstopRate = Lbf(node->GetFloat("bumpstop_rate", 0.0f)) / 0.0254f;
    }
    s->speedSteering = node->GetFloat("speed_sensitive_steering", 0.65f);
    s->wheelLock = DegToRad(node->GetFloat("wheel_lock", 27.5f));
}

void LoadCarPhysicsValues(CarSetup* s, const char* name) {
    char path[0x100];
    sprintf(path, "%s.car/physics.val", name);
    ValueTable* table = LoadValueTable(path);
    if (!table) {
        GamePanic("carsetup: can't get %s", path);
    }
    LoadCarChassisParams(s, table);
    FreeValueTable(table);
}

TweakMul* FindOrAddTweakMultiplier(const char* name) {
    for (int i = 0; i < 32; i++) {
        Tweak* t = &gCarTweaks[i];
        if (strcmp(t->name, name) == 0) {
            return &t->mul;
        }
    }
    for (int i = 0; i < 32; i++) {
        Tweak* t = &gCarTweaks[i];
        if (!t->name[0]) {
            SafeStrCopy(t->name, name, sizeof(t->name));
            ResetTweakMultipliers(&t->mul);
            return &t->mul;
        }
    }
    GamePanic("carsetup: out of tweaks!");
    return 0;
}

void ResetTweakMultipliers(TweakMul* m) {
    m->mass = 1.0f;
    m->inertia = 1.0f;
    m->engine = 1.0f;
    m->drive = 1.0f;
    m->bump = 1.0f;
    m->rebound = 1.0f;
    m->spring = 1.0f;
    m->grip = 1.0f;
    m->slip = 1.0f;
}

void ApplyTweakMultipliers(CarSetup* s, const TweakMul* m) {
    s->mass *= m->mass;
    s->mx *= m->inertia;
    s->my *= m->inertia;
    s->mz *= m->inertia;
    s->powerMax *= m->engine;
    s->torqueMax *= m->engine;
    s->finalDrive *= m->drive;
    s->grip *= m->grip;
    s->slip *= m->slip;
    for (int i = 0; i < 4; i++) {
        s->wheels[i].spring *= m->spring;
        s->wheels[i].bump *= m->bump;
        s->wheels[i].rebound *= m->rebound;
    }
}

}  // extern "C"
