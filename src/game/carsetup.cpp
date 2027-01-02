// The garage model and every race mode start with the same truck settings, then read
// Chassis, Transmission and EngineNormal from the truck's .car/physics.val.
// Pounds become kilograms, inches become meters and horsepower becomes watts. Gear ratios and RPM stay as written.
// The loader checks for Front and Rear but reads the spring and damper settings from Chassis. Both callers
// replace the temporary wheel radii with the sizes for the selected wheels.
// Race physics applies nine tuning multipliers per vehicle name. All stay at 1 because the garage
// never opens the tuning sliders. Runs but does nothing: a second step would scale mass, grip and tire slip to match
// a player's truck look, but no look is ever saved, so every truck gets factors of 1.
// Startup clears all 32 tuning entries. Retry, Restart and replay keep them.
// Talks to: carbody, caruimod, cartype, masslist, valtable.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/units.h"
#include "game/wheelsetup.h"
#include "game/strcopy.h"



#include "game/carsetup.h"
#include "game/mathutil.h"
#include "game/vec3_inl.h"

// Unit-local (port ODR: other units define a different Tweak).
namespace {
struct Tweak {
    // Name the multipliers are filed under; empty while the entry is free.
    char name[0x20];  // offset 0x0
    // All nine start at 1 when the slot gets a name. The garage never opens the tuning sliders.
    TweakMul mul;     // offset 0x20
};
}  // namespace

Tweak gCarTweaks[32];

void ResetTweakMultipliers(TweakMul* m);

// Zeros all 32 car tweak records, making every name slot available again.
void ClearCarTweaks(void) {
    for (int i = 0; i < 32; i++) {
        memset(&gCarTweaks[i], 0, sizeof(Tweak));
    }
}

// Unused: empty CarTypeEnd hook. The front-end loop never returns to AppShutdown.
void CarSetupEnd(void) {}

// Fills the setup with the default car: 3250 lb, 60 inch tracks and a 108 inch wheelbase, four gears (3.8, 2.2, 1.65,
// 1.15) with a final drive of 4, a 300 hp engine (redline 6000, idle 1000), and four wheels with a 14 inch radius,
// the rear springs lighter than the front.
void InitializeVehiclePhysicsParams(CarSetup* s) {
    memset(s, 0, sizeof(CarSetup));
    s->mass = Lb(3250.0f);
    s->mx = 64000.0f * Ft(Ft(Lb(1.0f)));
    s->mz = 10000.0f * Ft(Ft(Lb(1.0f)));
    s->my = 64000.0f * Ft(Ft(Lb(1.0f)));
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
    s->fsway = Lbf(120.0f) / kInch;
    s->rsway = Lbf(60.0f) / kInch;
    s->torqueMax = Ft(Lbf(250.0f));
    s->powerMax = Hp(300.0f);
    s->torqueRpm = 4800.0f;
    s->powerRpm = 8000.0f;
    s->redline = 6000.0f;
    s->idleSpeed = 1000.0f;
    s->drag = Ft(Lbf(1.0f / (2.0f * M_PI)));
    s->ebHeat = 1.0f;
    s->ebStrength = 1.0f;
    s->jbTime = 1.0f;
    // wheels 0/1 front, 2/3 rear
    for (int i = 0; i < 4; i++) {
        WheelSetup* w = &s->wheels[i];
        int front = (i & 2) == 0;
        w->rideHeight = In(5.0f);
        w->spring = front ? Lbf(400.0f) / kInch : Lbf(250.0f) / kInch;
        w->bump = front ? Lbf(130.0f) / kFoot : Lbf(130.0f) / kFoot;
        w->rebound = front ? Lbf(420.0f) / kFoot : Lbf(420.0f) / kFoot;
        w->bumpstopHeight = In(11.0f);
        w->bumpstopRate = Lbf(600.0f) / kInch;
        w->contact_stiffness = Lbf(2000.0f) / kInch;
        w->contact_damping = Lbf(600.0f / kFoot);
        w->radius = In(14.0f);
    }
    s->grip = 1.0f;
    s->slip = 1.0f;
    s->loadFactor = 1.0f;
    s->front_brake_bias = 0.7f;
    s->brake = Ft(Lbf(2000.0f));
    s->speedSteering = 1.0f;
    s->wheelLock = DegToRad(30.0f);
}

// Starts with the defaults and reads the chassis, gearbox and engine. Each wheel gets the same ride height
// and a temporary radius of 2. Front and rear can override the common rebound factor separately.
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
    s->collideCmHeight = In(node->GetFloat("collide_cm_height", In(30.0f) / kInch));
    f32 drag = node->GetFloat("air_drag", 6.0f);
    drag *= Ft(Ft(1.0f));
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

    s->grip = 1.5f * Clamp(node->GetFloat("grip", 1.1f), 0.05f, 1.2f);
    s->slip = 2.0f * node->GetFloat("slip", 1.0f);
    s->loadFactor = node->GetFloat("load_factor", 1.0f);
    s->brake *= node->GetFloat("brake_factor", 1.0f);
    s->fsway = Lbf(node->GetFloat("fsway", 120.0f)) / kInch;
    s->rsway = Lbf(node->GetFloat("rsway", 60.0f)) / kInch;
    f32 ride = In(node->GetFloat("ride_height", 5.0f));
    s->modelOffset.Set(0.0f, -s->collideCmHeight, -(s->balance - 0.5f) * s->wheelbase);
    if (node->Has("model_offset")) {
        AddScaledVec3(&s->modelOffset, s->modelOffset, node->GetVec3("model_offset"), In(1.0f));
    }

    // Only checks that both nodes are there (FindChild panics on a missing one); carbody and carmodel read them.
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
        w->bumpstopRate = Lbf(node->GetFloat("bumpstop_rate", 0.0f)) / kInch;
    }
    s->speedSteering = node->GetFloat("speed_sensitive_steering", 0.65f);
    s->wheelLock = DegToRad(node->GetFloat("wheel_lock", 27.5f));
}

// Fills s from "<name>.car/physics.val" through LoadCarChassisParams (CarUIModel::Load calls it for the menu car).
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

// Returns name's multipliers in gCarTweaks, claiming a free entry set to 1 if it has none; panics when all 32 are used.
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

// Sets all nine of m's multipliers to 1, so applying them changes nothing (FindOrAddTweakMultiplier calls it).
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

// Scales setup s by the tweak multipliers m (CarBody::Init passes the entry named after the car's vehicleName).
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
