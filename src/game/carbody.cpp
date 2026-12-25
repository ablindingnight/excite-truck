// Car body: truck chassis, suspension and wheel setup ("Chassis", "Front", "Rear", "susp_y",
// "squishy", "car_box", "car-volume"), terrain morph kicks, and per-car tuning accessors.
// Names are guesses apart from the strings.
// CarBody is 0x2700 bytes. Each tick StepCarBodies runs the AI drivers, then every car's pre-step, the
// mass lists and the rigid-body integrator, then applies drag, boost and air control; the player's truck
// (type tag PCAR) gets its own steering response and speed limiting.
// Talks to: rigid, masslist, cardyn (integrator), aicar, cardmg, sphcoll, carsnd, playcar.
#include "game/cardmg.h"
#include "game/sphcoll.h"
#include "game/amaster.h"
#include "game/driver.h"
#include "game/cammgr.h"
#include "game/joint.h"
#include "game/wheel.h"
#include "game/difficulty.h"
#include "game/cmdline.h"
#include "game/carstate.h"
#include "game/mem.h"
#include "game/physics.h"
#include "game/rigid.h"
#include "game/common.h"
#include "game/placecar.h"
#include "game/valtable.h"
#include "game/getenum.h"
#include "game/stuntpart.h"
#include "game/weather.h"
#include "game/rvec4.h"
#include "game/carsetup.h"
#include "game/csreplay.h"
#include "game/interlude.h"
#include "game/tutorial.h"
#include "game/carrival.h"
#include "game/phystask.h"
#include "game/random.h"
#include "game/loading.h"
#include "game/tunedash.h"
#include "game/popup.h"
#include "game/heightfld.h"
#include "game/ground.h"
#include "game/water.h"
#include "game/model.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/clamp01.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/red.h"
#include "game/carsound.h"
#include "game/plainvec.h"
#include "game/floatval.h"
#include "game/rvec.h"
#include "game/corner.h"
#include "game/nearzero.h"
#include "game/betarace.h"
#include "game/boostman.h"
#include "game/drawlist.h"

#include "game/raceopts.h"
#include <revolution/MTX/vec.h>
#include "game/collvol.h"

#include "game/carbody.h"
#include "game/engsnd.h"
#include "game/carmesh.h"
#include "game/carres.h"
#include "game/carelem.h"
#include "game/cargear.h"
#include "game/deity.h"
#include "game/idealline.h"
#include "game/rmtx.h"
#include "game/shapes.h"
#include "game/gamedb.h"
#include <string.h>
#include "game/masslist.h"
#include "game/mathutil.h"
#include "game/vecmul.h"
#include "game/groundvis.h"
#include "game/psys.h"
#include "game/units.h"
#include <math.h>
#include "game/eventtype.h"
#include "game/cartypes.h"
#include "game/gamemode.h"
#include "game/aicar.h"
#include "game/vec3_inl.h"
#include "game/carlayout.h"
#include "game/rpacket.h"
#include "game/trailevent.h"
#include "game/roadsound.h"
#include "game/surftype.h"
#include "game/springcar.h"
#include "game/idriver.h"
#include "game/ptrint.h"
#include "game/tiresnd.h"

// Two tuning values set together.
struct F32Pair {
    f32 a;  // offset 0x0
    f32 b;  // offset 0x4
};

struct CollShape;

struct BodyDesc;

struct RPacket;

void ResetCarBody(CarBody* car);

// The car body's tuning: the live bodies, then the landing, drive and heat (boost) tunables.
struct LandingTune {
    f32 maxBoostTime;            // 0x0: "OK Landing Max Boost Time"
    f32 minAirTime;              // 0x4: "OK-Landing Min Air-time Required"
    f32 boostTimePerAirTime;     // 0x8: "OK-Landing Boost Time += (Air-time X"
    f32 boostTime;               // 0xC: "OK-Landing Boost Time ="
    f32 tiltLimitLong;           // 0x10: the landing tilt limit after 3 s in the air
    f32 tiltLimitShort;          // 0x14: the landing tilt limit up to 2.9 s in the air
    f32 boostStrength;           // 0x18: "OK-Landing Boost Strength"
    f32 maxSpeed;                // 0x1C: "OK-Landing Max Speed" (added to the truck's boost top speed)
    f32 maxSink;                 // 0x20: an OK landing needs a sink speed under this
    f32 unused24;                // 0x24: never used
    void Reset(void) {
        maxBoostTime = 2.5f;
        minAirTime = 2.0f;
        boostTimePerAirTime = 0.5f;
        boostTime = 1.0f;
        boostStrength = 2.0f;
        maxSpeed = 180.0f;
        maxSink = 100.0f;
        tiltLimitLong = 0.975f;
        tiltLimitShort = 0.975f;
    }
};

struct DriveTune {
    f32 fullBoostTime;      // 0x0: the drive boost's time at full duration
    f32 minJumpAirTime;     // 0x4: the air time a jump needs (HasCarReachedJumpAirTime)
    f32 unused08;           // 0x8: set, never read
    f32 boostScale;         // 0xC: GetDriveBoostScale
    f32 tiltLimit;          // 0x10: the landing tilt limit on a jump
    f32 unused14;           // 0x14: never used
    f32 boostStrength;      // 0x18: the boost strength during a drive boost
    f32 maxSpeed;           // 0x1C: added to the boost top speed during a drive boost
    void Reset(void) {
        fullBoostTime = 6.0f;
        minJumpAirTime = 1.0f;
        unused08 = 2.0f;
        boostScale = 1.0f;
        boostStrength = 1.5f;
        maxSpeed = 180.0f;
        tiltLimit = 0.975f;
    }
};

struct HeatTune {
    f32 fadeRateGround;          // 0x0: "TEMP fade rate (ground)"
    f32 fadeRateAir;             // 0x4: "TEMP fade rate (air)"
    f32 fadeRateSunk;            // 0x8: the fade rate while sunk in water
    f32 burnRate;                // 0xC: "TEMP burn rate"
    f32 airDragScale;            // 0x10: scales the drag after 0.25 s in the air
    f32 boostStrength;           // 0x14: "Boost strength"
    f32 heatAfterOverheat;       // 0x18: the engine heat once an overheat starts
    f32 damagedHeatCap;          // 0x1C: the heat cap of a damaged player truck
    f32 overheatTime;            // 0x20: "Overheat time"
    f32 overheatThrottle;        // 0x24: "Overheat throttle"
    f32 overheatBraking;         // 0x28: "Overheat braking"
    f32 overheatTargetSpeed;     // 0x2C: "Overheat target speed" (mph)
    f32 nonboostSlowdown;        // 0x30: "Nonboost slowdown"
    f32 maxSpeed;                // 0x34: added to the boost top speed in heat mode
    f32 boostTimePerAirTime;     // 0x38: the landing boost time per second of air time, in heat mode
    f32 boostTime;               // 0x3C: the landing boost time, in heat mode
    void Reset(f32 burn, int e3) {
        fadeRateGround = 0.05f * (e3 ? 1.5f : 1.0f);
        fadeRateAir = 0.1f * (e3 ? 1.5f : 1.0f);
        fadeRateSunk = 2.0f;
        burnRate = burn;
        airDragScale = 1.0f;
        boostStrength = 3.7f;
        heatAfterOverheat = 0.625f;
        damagedHeatCap = 0.0f;
        overheatTime = 6.25f;
        overheatBraking = 0.5f;
        overheatThrottle = 1.0f;
        overheatTargetSpeed = 145.0f;
        nonboostSlowdown = 1.0f;
        boostTimePerAirTime = 1.0f;
        boostTime = 0.5f;
        maxSpeed = 170.0f;
    }
};

f32 GetDriveBoostScale(void);
void UpdateFlappingParts(CarBody* car);
void RegisterCarBodyTunables(void);

CarBody* gCarBodies[kRaceCarSlots];             // the live car bodies (aicar and betarace read them too)
static LandingTune landingTune;
static DriveTune driveTune;
static HeatTune heatTune;


f32 lbl_8055A3A0 = 1.0f;  // physics writes it
f32 gOffroadSpeedFactor = 0.9f;  // offroad speed factor
f32 gWaterSpeedFactor = 0.9f;  // water speed factor
u8 gEnableStalling = 1;      // enable stalling
f32 gCarGlideLiftGain = 1.5f;
u8 gEnableAirSpin = 1;

s32 gCarBodyCount;
s32 lbl_8055E4D4;
f32 gAirGravityScale;
F32Pair gTurboTimes;
f32 gExtraSpeedBoostTuning[2];
f32 gBadLandingBounceTime;
u8 gHeatMode;
u8 gBlinkNonCollidingCars;
u8 gCarHardLandingEnabled;  // only ever cleared at init: never set on retail, so the hard-landing branch is dead
u8 gZoneLimiterShown;  // the zone-mode limiter message was shown

// v holds horsepower, power rpm, peak torque, torque rpm, idle rpm and drag.
// The low side fits 30% of peak torque at idle. The high side fits the power point.
// Both sides add back the linear drag term. Extra falloff starts at the power rpm.
void BuildEngineTorqueCurve(EngineCurve* curve, const f32* v) {
    f32 powerPointTorque, highB, lin, peakRpm, idleRpm;  // names unproven
    f32 torqueRpm, peak, hp, d, a, slope, con, low, peak2, b;
    curve->falloffStart = v[1];
    curve->drag = 1.3515152f * (v[5]);
    curve->peak = v[3];
    powerPointTorque = 5252.0f * v[0] / MaxF(v[1], 0.00001f);  // torque at the hp point
    torqueRpm = v[3];
    peak = 1.3515152f * v[2];
    hp = 1.3515152f * powerPointTorque;
    curve->floor = 0.0f;
    // The span from peak torque to the falloff start.
    d = curve->falloffStart;
    d = d - torqueRpm;
    a = (hp - peak) / MaxF(Sq(d), 0.00001f);
    // The parabola's slope factor, worked out but never used.
    slope = -2.0f * a;
    // Past falloffStart the torque falls by falloffRate per rpm. Writing falloffStart back to itself is a no-op, kept
    // on purpose.
    curve->falloffStart = 1.0f * curve->falloffStart;
    curve->falloffRate = hp / 8000.0f;
    con = a * Sq(torqueRpm);
    low = 0.3f * v[2];
    peak2 = 1.3515152f * v[2];
    lin = -2.0f * a;
    lin = lin * torqueRpm;
    curve->hiA = a;
    low = 1.3515152f * low;
    highB = curve->drag;
    highB = highB + lin;
    curve->hiC = peak + con;
    curve->hiB = highB;
    peakRpm = curve->peak;
    idleRpm = v[4];
    d = idleRpm - peakRpm;
    b = (low - peak2) / MaxF(Sq(d), 0.0001f);
    curve->loA = b;
    curve->loB = curve->drag + -2.0f * b * peakRpm;
    curve->loC = peak2 + b * Sq(peakRpm);
}
// Not called. Helper name unproven.
static f32 RpmFromRad(f32 angular_speed) { return angular_speed / (2.0f * M_PI / 60.0f); }

void BuildTorqueCurveFromConfig(EngineCurve* curve, const CarSetup* cfg, f32 power_scale, f32 torque_rpm_scale,
                                f32 power_rpm_scale) {
    f32 v[6];
    v[0] = cfg->powerMax * power_scale / 746.0f;
    v[2] = cfg->torqueMax * power_scale / (4.45f * 0.305f);
    v[1] = cfg->powerRpm * power_rpm_scale;
    v[3] = cfg->torqueRpm * torque_rpm_scale;
    v[4] = cfg->idleSpeed;
    v[5] = cfg->drag;
    BuildEngineTorqueCurve(curve, v);
}
static f32 SafeInv(f32 x) { return 1.0f / MaxF(x, 0.01f); } /* Helper name unproven */

f32 GetCarBoostStrength(CarBody* car) {
    f32 boost_strength;
    if (car->driveBoostActive) {
        boost_strength = driveTune.boostStrength;
    } else {
        boost_strength = landingTune.boostStrength;
    }
    return car->look.boost_strength_factor * boost_strength;
}

f32 GetCarTopSpeed(CarBody* car) {
    f32 speed_offset;
    if (car->driveBoostActive) {
        speed_offset = driveTune.maxSpeed;
    } else if (gHeatMode) {
        speed_offset = heatTune.maxSpeed;
    } else {
        speed_offset = landingTune.maxSpeed;
    }
    return car->look.boost_top_speed + speed_offset;
}

f32 GetLandingAirTimeBoostFactor(void) {
    if (gHeatMode) {
        return heatTune.boostTimePerAirTime;
    }
    return landingTune.boostTimePerAirTime;
}

f32 GetLandingBoostTime(void) {
    if (gHeatMode) {
        return heatTune.boostTime;
    }
    return landingTune.boostTime;
}

f32 GetDriveBoostScale(void) { return driveTune.boostScale; }

// Resets the car body tunables (when asked) and registers them with the debug tuner.
void RegisterCarBodyTunables(void) {
    static bool firstTime = true;  // reset the tunables to their defaults
    if (firstTime) {
        landingTune.Reset();
        driveTune.Reset();
        gExtraSpeedBoostTuning[0] = 30.0f;
        gExtraSpeedBoostTuning[1] = 2.0f;
    }
    AddTuneFloat("Bad landing bounce time", &gBadLandingBounceTime, 0.0f, 5.0f, 0.25f);
    AddTuneFloat("Offroad speed factor", &gOffroadSpeedFactor, 0.1f, 1.0f, 0.1f);
    AddTuneFloat("Water speed factor", &gWaterSpeedFactor, 0.1f, 1.0f, 0.1f);
    int e3 = OptE3Demo();
    f32 burn = 0.4f * (e3 ? 0.625f : 1.0f);
    if (firstTime) {
        heatTune.Reset(burn, e3);
        gAirGravityScale = 1.7f;
    }
    if (GetPhysicsRaceOpts()->type & kEventOkLandingBoost) {
        AddTuneFloat("OK-Landing Min Air-time Required", &landingTune.minAirTime, 0.0f, 1.5f, 0.1f);
        AddTuneFloat("OK-Landing Max Speed", &landingTune.maxSpeed, 140.0f, 200.0f, 5.0f);
        AddTuneFloat("OK-Landing Boost Strength", &landingTune.boostStrength, 0.25f, 6.0f, 0.25f);
        AddTuneFloat("OK-Landing Boost Time =", &landingTune.boostTime, 0.0f, 4.0f, 0.25f);
        AddTuneFloat("OK-Landing Boost Time += (Air-time X", &landingTune.boostTimePerAirTime, 0.0f, 4.0f, 0.25f);
        AddTuneFloat("OK Landing Max Boost Time", &landingTune.maxBoostTime, 1.0f, 12.0f, 1.0f);
    }
    if (GetPhysicsRaceOpts()->type & kEventEngineHeat) {
        AddTuneFloat("TEMP fade rate (ground)", &heatTune.fadeRateGround, 0.0f, 2.0f, 0.05f);
        AddTuneFloat("TEMP fade rate (air)", &heatTune.fadeRateAir, 0.0f, 2.0f, 0.05f);
        AddTuneFloat("TEMP burn rate", &heatTune.burnRate, 0.0f, 2.0f, 0.05f);
        AddTuneFloat("Boost strength", &heatTune.boostStrength, 0.25f, 6.0f, 0.25f);
        AddTuneFloat("Overheat time", &heatTune.overheatTime, 0.0f, 10.0f, 0.25f);
        AddTuneFloat("Overheat braking", &heatTune.overheatBraking, 0.0f, 1.0f, 0.1f);
        AddTuneFloat("Overheat throttle", &heatTune.overheatThrottle, 0.0f, 1.0f, 0.1f);
        AddTuneFloat("Overheat target speed", &heatTune.overheatTargetSpeed, 0.0f, 180.0f, 5.0f);
        AddTuneFloat("Nonboost slowdown", &heatTune.nonboostSlowdown, 0.0f, 10.0f, 0.25f);
    }
    if (GetDifficultyTuningBool("unlimited_turbo")) {
        heatTune.burnRate = 0.0f;
    } else {
        heatTune.burnRate = burn;
    }
    firstTime = false;
}

void FadePostRaceCarState(CarStateBlock* state) {
    f32 fade_delay = GetRandomFloatInRange(4, 0.6f, 0.85f);
    f32 fade_offset = GetRandomFloatInRange(4, 0.05f, 0.25f);
    f32 state_time = GetCarStateTime(state);
    if (state_time > fade_delay && state_time > fade_offset) {
        FadeCarStateColors(state, state_time - fade_offset);
    }
}

void InitCarBodyModule(void) {
    static bool firstInit = true;
    u32 flags = GetPhysicsRaceOpts()->type;
    gHeatMode = (flags >> 19) & 1;
    gCarBodyCount = 0;
    AllocMassLists(8);
    ResetLooseWheels();
    lbl_8055E4D4 = 1;
    RegisterCarBodyTunables();
    if (firstInit) {
        gTurboTimes.a = 10.0f;
        gTurboTimes.b = 2.0f;
    }
    firstInit = false;
    AddTuneSwitch("Enable Stalling", &gEnableStalling);
    gCarHardLandingEnabled = 0;
    CarDamageBegin();
}

void ShutdownCarBodyModule(void) {
    CarDamageEnd();
    ClearLooseWheels();
    FreeMassList();
}

void CreateCarManagers(void) {
    CreateCarElemMgr();
    CreateCarGearMgr();
}

CarBody::CarBody(void) {
    block.surface_flags = -1;
    AddMassListCar();
    gCarBodies[gCarBodyCount++] = this;
}

  // carlayout.cpp
void OnCarBodyInit(CarBody* p, CarDesc* desc);
void LoadCarBodyMesh(CarBody* car, const CarDesc* cfg);
CarSoundBase* CreateCarSound(CarBody* p);
void BuildCarBodyCollision(CarBody* car, CarDesc* desc);
struct BodyDesc;

// CarBody::Init: copies the descriptor's identity and setup blocks, reads the chassis tuning from
// "<model>.car/physics.val" (camera, head positions in inches, suspension, speed limiter, gravity boosts),
// sets up the rigid body, wheels, collision shapes and sub-systems, then resets the body.
void CarBody::Init(BodyDesc* d) {
    CarDesc* cd = (CarDesc*)d;
    char path[0x50];
    CarSetup setup;
    remote_air_control = 0;
    model = cd->lodModel;
    color = cd->color;
    model_flags = cd->def.vehicle_groups;
    if (model_flags == 0) {
        model_flags = 0x0FF807FF;
    }
    if (GetPhysicsRaceOpts()->type & 0x400) {
        model_flags |= 0x80000000;
    }
    index = cd->index;
    def = cd->def;
    layout = GetCarLayout(def.vehicleName);
    s32 id = def.vehicle;
    block = cd->start;
    state_block = FindVehicleBlockById(id);
    if (!AreRivalsEnabled()) {
        state_block = 0;
    }
    // Load chassis parameters from physics.val, converting head positions from inches to meters and pitch to radians.
    SafeSprintf(path, 0x50, "%s.car/physics.val", def.vehicleName);
    ValueTable* table = LoadValueTable(path);
    ValueNode* chassis = table->FindChild("Chassis");
    chase_camera_dist = chassis->GetFloat("chase_camera_dist", 0.0f);
    chase_camera_height = chassis->GetFloat("chase_camera_height", 0.0f);
    const ValVec3& head = chassis->GetVec3("head_pos");
    head_pos.Set(head);
    lookback_head_pos.x = head_pos.x;
    lookback_head_pos.x *= 0.2f;
    lookback_head_pos.y = head_pos.y;
    lookback_head_pos.y += 3.0f;
    lookback_head_pos.z = head_pos.z;
    const ValVec3& back = chassis->GetVec3Or("lookback_head_pos", lookback_head_pos);
    lookback_head_pos.Set(back);
    ScaleVector(&head_pos, head_pos, In(1.0f));
    ScaleVector(&lookback_head_pos, lookback_head_pos, In(1.0f));
    head_pitch = 0.0174f * chassis->GetFloat("head_pitch");
    const char* treeClasses = "light\0medium\0heavy\0\0";
    treehit_class = GetEnumOr(chassis, "treehit_class", treeClasses, 1);
    GetPlayerLook(&look, def.vehicle);
    ApplyDamageFactor(cd->index, &look);
    unlimited_turbo = (FindVehicle(def.vehicle)->flags >> 2) & 1;
    LoadCarChassisParams(&setup, table);
    ApplyTweakMultipliers(&setup, FindOrAddTweakMultiplier(def.vehicleName));
    setup.mass = setup.mass * look.mass_factor;
    setup.grip = setup.grip * (0.5f * (look.gripFactorA + look.gripFactorB));
    setup.slip = setup.slip * look.tire_slip_factor;
    for (s32 i = 0; i < 4; i++) {
        ValueNode* axle = table->FindChild((i == 0 || i == 1) ? "Front" : "Rear");
        wheels[i].radius = cd->wheelSize[i];
        wheels[i].compression_limit_y = In(axle->GetFloat("max_compression", 8.0f)) - wheels[i].radius;
        setup.wheels[i].radius = wheels[i].radius;
    }
    // Convert the setup mass back to lb and the moments of inertia to lb*ft^2 for the rigid body.
    cd->mass = setup.mass / 0.4545f;
    cd->ix = setup.mx / (0.4545f * 0.305f * 0.305f);
    cd->iy = setup.my / (0.4545f * 0.305f * 0.305f);
    cd->iz = setup.mz / (0.4545f * 0.305f * 0.305f);
    RigidBody::Init(d);
    src = InitDeityCarSlot(index, this);
    RegisterRaceCar(this, index);
    suspension_y_offset = -In(chassis->GetFloat("susp_y", 0.0f));
    wheel_lock = setup.wheelLock;
    speed_limit = Mph(1000.0f);
    if (GetPhysicsRaceOpts()->type != kEventZone) {
        speed_limit = Mph(look.speed_limiter_offset + chassis->GetFloat("speed_limiter", speed_limit));
    } else if (!gZoneLimiterShown) {
        gZoneLimiterShown = 1;
        DebugPrint("%s", "CAR: Disabling speed limiter in zone mode.");
    }
    gravity_boost = chassis->GetFloat("gravity_boost", 0.0f);
    down_gravity_boost = chassis->GetFloat("down_gravity_boost", gravity_boost);
    squishy = chassis->GetBool("squishy", 0);
    offset = setup.modelOffset;
    CollVolume::PostUpdate();
    if (type == 'ACAR') {
        setup.torqueBalance = 0.75f;
    }
    // Push the tuned setup into the physics solver, copy wheel anchors, and create collision, damage, mesh, and audio.
    setupA = setup;
    setupB = setupA;
    ApplyCarSetupToPhysics(index, &setupA);
    CrossSet* params = 0;
    GetMassListCx(index, &params);
    for (int w = 0; w < 4; w++) {
        ValVec3* d = &wheels[w].local;
        d->Set(params->wheel_anchors[w].x, params->wheel_anchors[w].y, params->wheel_anchors[w].z);
    }
    OnCarBodyInit(this, cd);
    BuildCarBodyCollision(this, cd);
    InitializeCarDamage(this, cd);
    LoadCarBodyMesh(this, cd);
    bool player = cd->kind == 'PCAR';
    engineSound = CreateEngineSound(this);
    if (player) {
        tireSound = CreateTireSound(this);
    } else {
        tireSound = 0;
    }
    car_sound = CreateCarSound(this);
    NotifyCarInit(index);
    FreeValueTable(table);
    u8 trees = 0;
    if (player && GetDifficultyTuningBool("player_destroys_trees")) {
        trees = 1;
    }
    destroys_trees = trees;
    if (GetPhysicsRaceOpts()->type == kEventCrush) {
        destroys_trees = 1;
    }
    ResetCarBody(this);
}

struct Joint;

// A point in body space, made relative to the centre of mass.
static inline RVec3 BodyPoint(const CarBody* car, f32 x, f32 y, f32 z) {
    RVec3 at(x, y, z);
    RVec3 r;
    SubtractVec3(&r, at, car->offset);
    return r;
}

// Builds the body's collision: two wheel contact corners at the "wheel" joint, then a group of twelve spheres
// sized from the model's bounding box (front, middle and rear rows) and a box around the whole body.
void BuildCarBodyCollision(CarBody* car, CarDesc* desc) {
    f32 minX = 0.0f;
    f32 maxX = 0.0f;
    f32 minY = 0.0f;
    f32 maxY = 0.0f;
    f32 minZ = 0.0f;
    f32 maxZ = 0.0f;
    f32 stiff;
    f32 damp;
    stiff = 50000.0f;
    f32 mass = 4938240000.0f;
    f32 invMass = 0.5f / mass;
    damp = 0.3f;
    // Add left/right wheel contact corners from the "wheel" joint and offset the model bounds into body space.
    GetModelBounds(car->model, &minX, &maxX, &minY, &maxY, &minZ, &maxZ);
    Joint* wheel = CreateJoint(car->model, "wheel", -1);
    if (wheel) {
        ValVec3* wheel_origin = GetJointBaseOrigin(wheel);
        AddBodyCorner(car, RVec3(wheel_origin->x, maxY + car->offset.y + In(4.0f), wheel_origin->z), 2.0f * stiff);
        AddBodyCorner(car, RVec3(-wheel_origin->x, maxY + car->offset.y + In(4.0f), wheel_origin->z), 2.0f * stiff);
        FreeJoint(wheel);
    }
    minY = MaxF(minY, 0.2f);
    RVec3 model_offset = car->offset;
    minX += model_offset.x;
    maxX += model_offset.x;
    minY += model_offset.y;
    maxY += model_offset.y;
    minZ += model_offset.z;
    maxZ += model_offset.z;
    if (car->def.type == kCarTrailer && !(GetPhysicsRaceOpts()->type & 0x1000)) {
        maxZ -= In(30.0f);
    }
    car->front_extent_z = maxZ;
    // Populate the body's sphere group with 12 bumper/side spheres spanning rear, middle, and front rows.
    SphereGroup* shape = new ("car-volume") SphereGroup(&car->mtx, car);
    car->body_shape = shape;
    const f32 midRadius = 0.36f * 1.25f;
    f32 zRear = maxZ - midRadius;
    f32 yMid = midRadius + minY;
    f32 a = maxX - midRadius;
    f32 b = 0.8f * a;
    f32 yRear = 0.36f + minY;
    f32 h = 0.5f * (maxY - minY);
    f32 zMid = 0.5f * (minZ + maxZ);
    f32 zRearMid = 0.5f * (zRear + zMid);
    f32 ySide = minY + h;
    RVec3 rear(0.7f, 0.1f, 1.0f);
    RVec3 mid(0.7f, 0.1f, 1.0f);
    f32 xSide = maxX - h;
    f32 zFront = 0.45f + minZ;
    f32 yFront = 0.45f + minY;
    f32 xFront = maxX - 0.45f;
    f32 zFrontMid = 0.5f * (zFront + zMid);
    RVec3 front(0.7f, 0.1f, 1.0f);
    AddSpherePart(car->body_shape, BodyPoint(car, -b, In(10.0f) + yRear, zRear), mid, 0.36f, stiff, damp, mass,
                  invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, 0.0f, In(10.0f) + yRear, zRear), mid, 0.36f, stiff, damp, mass,
                  invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, b, In(10.0f) + yRear, zRear), mid, 0.36f, stiff, damp, mass, invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, -a, In(10.0f) + yMid, zRearMid), mid, midRadius, stiff, damp, mass,
                  invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, a, In(10.0f) + yMid, zRearMid), mid, midRadius, stiff, damp, mass,
                  invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, 0.8f * -xSide, In(10.0f) + ySide, zMid), rear, h, stiff, damp, mass,
                  invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, 0.8f * xSide, In(10.0f) + ySide, zMid), rear, h, stiff, damp, mass,
                  invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, -xFront, In(10.0f) + yFront, zFrontMid), front, 0.45f, stiff, damp,
                  mass, invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, xFront, In(10.0f) + yFront, zFrontMid), front, 0.45f, stiff, damp,
                  mass, invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, -xFront, In(10.0f) + yFront, zFront), front, 0.45f, stiff, damp, mass,
                  invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, 0.0f, In(10.0f) + yFront, zFront), front, 0.45f, stiff, damp, mass,
                  invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, xFront, In(10.0f) + yFront, zFront), front, 0.45f, stiff, damp, mass,
                  invMass);
    // Use one box for the whole sphere group. PCAR takes different friction flags from other bodies.
    RVec3 center(0.5f * (maxX + minX), 0.5f * (maxY + minY), 0.5f * (maxZ + minZ));
    OrientedBoxShape* box = new ("car_box") OrientedBoxShape(
        &car->mtx, center, car, 5.0f * stiff, damp, 0.5f * (maxX - minX), 0.5f * (maxY - minY), 0.5f * (maxZ - minZ));
    SetSphereGroupBox(car->body_shape, box);
    car->AddShape(car->body_shape);
    car->uses_ground_collision = 1;
    car->body_shape->SetSurface(kSurfaceCar);
    if (car->type == 'PCAR') {
        car->body_shape->SetCarFrictionFlags(1);
    } else {
        car->body_shape->SetCarFrictionFlags(6);
    }
}

void OnCarBodyInit(CarBody* p, CarDesc* desc) {}

void FreeCarFlappingParts(CarBody* car);

CarBody::~CarBody(void) {
    NotifyCarDestroyed(index);
    if (engineSound) {
        delete engineSound;
    }
    if (tireSound) {
        delete tireSound;
    }
    delete car_sound;
    FreeCarFlappingParts(this);
    DecrementLayoutReference(layout);
    gCarBodyCount--;
}

void CarBody::Reset(void) {
    mtx = block.place;
    Transform();
    RigidBody::Reset();
    ResetCarBody(this);
}

void SetCarBodyScale(CarBody* car, f32 scale);

// Puts the body back to its start state: clears the suspension/sway/damage state, the joints and the
// wheels, re-places the car on its start pose and reapplies the tuned setup.
void ResetCarBody(CarBody* car) {
    car->scale = 0.0f;
    SetCarBodyScale(car, 1.0f);
    car->boost = 0.0f;
    car->air_gravity_blend = 1.0f;
    car->squish_offset.x = 0.0f;
    car->squish_offset.y = 0.0f;
    car->squish_offset.z = 0.0f;
    car->squish_velocity.x = 0.0f;
    car->squish_velocity.y = 0.0f;
    car->squish_velocity.z = 0.0f;
    car->squish_pitch_input = 0.0f;
    ClearCarStuck(car);
    car->nAdded = car->nSub;
    SetCarLink(car, 0);
    // Clear driver inputs, boost/air timers, sway, damage, and spin state.
    car->clutch_engagement = 0.0f;
    car->forwardSpeed = 0.0f;
    car->speed = 0.0f;
    car->engineRpm = 0.0f;
    car->driven_wheel_speed = 0.0f;
    car->handbrake_input = 0.0f;
    car->brake_input = 0.0f;
    car->throttleInput = 0.0f;
    car->steerInput = 0.0f;
    car->clutch_engagement = 1.0f;
    car->drive_brake = 0.0f;
    car->drive_throttle = 0.0f;
    car->steerAmount = 0.0f;
    car->requested_drive_throttle = 0.0f;
    car->rollInput = 0.0f;
    car->pitchInput = 0.0f;
    car->smoothed_throttle = 0.0f;
    car->look_back = 0;
    car->boostHeld = 0;
    car->throttle_pressed = 0;
    car->self_right_time = 0.0f;
    car->airTime = 0.0f;
    car->f2594 = 0.0f;
    car->boostHeldTime = 0.0f;
    car->air_speed = 0.0f;
    car->overheatTime = 0.0f;
    car->bad_landing_bounce_time = 0.0f;
    car->boostTime = -5.0f;
    car->usingBoost = 0;
    car->driveBoostActive = 0;
    car->turboTimeLeft = 0.0f;
    car->timeInWater = 0.0f;
    car->engineHeat = 0.0f;
    car->ground_normal.x = 0.0f;
    car->ground_normal.y = 1.0f;
    car->ground_normal.z = 0.0f;
    car->groundedWheels = 0;
    car->sway_velocity.x = 0.0f;
    car->sway_velocity.y = 0.0f;
    car->sway_velocity.z = 0.0f;
    car->sway_angle.x = 0.0f;
    car->sway_angle.y = 0.0f;
    car->sway_angle.z = 0.0f;
    car->sway_accel.x = 0.0f;
    car->sway_accel.y = 0.0f;
    car->sway_accel.z = 0.0f;
    car->ilpos = 0;
    car->steerYawDamping = 0;
    car->terrain_launch_time = 0.0f;
    car->damage_state = 0;
    car->damage = 0.0f;
    car->display_damage = 0.0f;
    car->min_damage = 0.0f;
    car->damage_display_delay = 0.0f;
    car->stuckTime = 0.0f;
    memset(&car->crash_time, 0, 8);
    car->landing_settle_frame = 0;
    car->jump_boost_pending = 0;
    car->jump_boost_active = 0;
    car->air_spin_chain_direction = 0;
    car->air_spin_direction = 0;
    car->spin_left_input_time = 0.0f;
    car->spin_right_input_time = 0.0f;
    car->spin_buttons_release_time = 0.0f;
    car->spin_end_time = 0.0f;
    car->air_spin_count = 0;
    car->spin_passed_half_turn = 0;
    car->stallTime = 0.0f;
    car->spinout_time_left = 0.0f;
    car->stuck = 0;
    SetMassListFlag(car->index, 0);
    car->damaged_wheel = -1;
    car->push.x = 0.0f;
    car->push.y = 0.0f;
    car->push.z = 0.0f;
    // Reapply tuned setup and clear goal/ease vectors, body joints, and wheel state.
    ApplyCarSetupToPhysics(car->index, &car->setupA);
    for (int i = 0; i < 162; i++) {
        memset(&car->goal[i], 0, sizeof(RVec3));
        car->goal[i].x = 0.0f;
        car->goal[i].y = 0.0f;
        car->goal[i].z = 0.0f;
        car->ease[i].x = 0.0f;
        car->ease[i].y = 0.0f;
        car->ease[i].z = 0.0f;
    }
    CbJoint* j = car->joints;
    for (int i = 0; i < 18; i++, j++) {
        j->spin = 0.0f;
        j->angle = 0.0f;
        j->state = 0;
        j->valid = 0;
        j->cur.Identity();
        j->prev.Identity();
    }
    car->broken_parts = 0;
    car->damage_model_flags = 0;
    CbWheel* w = car->wheels;
    for (int i = 0; i < 4; i++, w++) {
        w->angle = 0.0f;
        w->rpm = 0.0f;
        w->angularSpeed = 0.0f;
        w->camber_angle = 0.0f;
        w->steer = 0.0f;
        w->v10 = 0.0f;
        w->prevSuspensionTravel = 0.0f;
        w->suspensionTravel = 0.0f;
        w->grounded = 0;
        w->contact.x = 0.0f;
        w->contact.y = 0.0f;
        w->contact.z = 0.0f;
        w->local.x = 0.0f;
        w->local.y = 0.0f;
        w->local.z = 0.0f;
        w->plane.force_right = 0.0f;
        w->plane.force_forward = 0.0f;
        w->plane.ground.x = 0.0f;
        w->plane.ground.y = 0.0f;
        w->plane.ground.z = 0.0f;
        w->normal.x = 0.0f;
        w->normal.y = 1.0f;
        w->normal.z = 0.0f;
        w->groundH = 0;
        w->comp = 0.0f;
        w->sound = 0;
        w->flags = 0;
    }
    // Place the car back on its start pose, restore damage state, and reset wipers and sound.
    IdealFollower* f = GetDeityCar(car->index)->Ideal();
    f->il.mode = 0;
    InitCarStart(&car->block, car->index, car->def.type);
    car->SetState(&car->block);
    f->ClearFlag();
    RestoreDamageState(car, !IsReplayPlaying() ? &car->state : &car->saved);
    car->body_shape->Reset();
    if (GetWeatherDef()->precip == 1) {
        StartCarWipers(car);
    }
    car->light_scale = 1.0f;
    car->target_light_scale = 1.0f;
    car->placement_serial = 0;
    car->placement_time = -1000.0f;
    car->last_hit_time = -1000.0f;
    car->air_gravity = kGravity;
    car->car_sound->Reset();
}

void CarBody::PostRace(void) {
    if (state_block) {
        SaveDamageState(this, &state);
        StoreCarState(state_block, &state);
        if (GetPostRaceMode() == 2 && type != 'PCAR' && !(def.flags & 4)) {
            FadePostRaceCarState(state_block);
            CopyCarStateBlock(state_block, &state);
        }
    }
}

void UpdatePlayerCarControls(void);

f32 GetLandingAirTimeBoostFactor(void);
f32 GetLandingBoostTime(void);
int HasCarReachedJumpAirTime(CarBody* car);

// Current simulation time; helper name unproven.
static inline f32 PhysicsTime() { return gPhysicsTime; }

// Computes desired nose pitch error from target pitch and current nose angle. Name unproven.
static inline f32 DesiredNose(f32 pitch, f32 nose) { return 0.25f * pitch - nose; }
/* Helper name unproven: the car's right axis, the first row of its matrix. */
static inline const Vec* RightOf(CarBody* car) {
    const ValMatrix* m = &car->mtx;
    return &m->rot.x;
}

// Before a physics step: copy the solver's wheel ground points/normals in, run the timers (stun, wheelie, air,
// boost, heat, spin), apply the self-righting, stunt, landing, ramp, water, slope and steering forces/torques,
// track boost/overheat state and tricks (flips and spins counted while airborne), and drive the sound/FX hooks.
void PreStepCarBody(CarBody* car) {
    ContactSet* sol;
    // Clamp controls while loading, refresh solver wheel contacts, and track boost hold.
    if (IsLoadingActive()) {
        car->steerInput = 0.0f;
        car->throttleInput = 0.0f;
        car->brake_input = 1.0f;
        car->boostHeld = 0;
    }
    if (car->unlimited_turbo) {
        car->turboTimeLeft = gTurboTimes.a;
    }
    GetCarContactSet(car->index, &sol);
    for (int i = 0; i < 4; i++) {
        CbWheel* w = &car->wheels[i];
        const MassVec& g = sol->ref[i];
        w->plane.ground.Set(g.x, g.y, g.z);
        const MVec4& n = sol->nrm[i];
        w->normal.Set(n.x, n.y, n.z);
    }
    if (car->boostHeld) {
        car->boostHeldTime += kFrameTime;
    } else {
        car->boostHeldTime = 0.0f;
    }
    // Apply airborne spinout torque and emit boost or throttle-lift backfire events.
    car->spinout_time_left = MaxF(0.0f, car->spinout_time_left - kFrameTime);
    if (!NearZero(car->spinout_time_left)) {
        if (car->speed < Mph(20.0f)) {
            car->spinout_time_left = MinF(car->spinout_time_left, 0.5f);
        }
        if (car->groundedWheels > 2) {
            f32 roll = PSVECDotProduct(&car->avel, &car->mtx.rot.y);
            if (FAbs(roll) < 2.0f) {
                f32 a = LerpRange(0.0f, 1.0f, 0.0f, 1.0f, car->spinout_time_left);
                f32 m = car->Mass();
                f32 gain = LerpRange(Mph(10.0f), Mph(30.0f), 0.0f, 1.0f, car->speed);
                f32 k = gain * (m * 100.0f * kGravity * 0.305f * a);
                RVec3 t;
                ScaleVector(&t, car->mtx.rot.y, roll > 0.0f ? k : -k);
                car->AddTorque(t);
            }
        }
    }
    if (car->boostTime > 0.01f || car->usingBoost) {
        BackfireEvt ev;
        ev.car = car->index;
        ev.x = 1.0f;
        ev.engineRpm = car->engineRpm;
        ev.mode = -1;
        AppendPhysMsg(kPhysMsgBackfire, &ev, sizeof(ev));
    }
    if (car->smoothed_throttle - car->throttleInput > 0.2f) {
        car->smoothed_throttle = 0.0f;
        if (RandomInt(4, 10) < 3) {
            car->car_sound->PlayBackfire();
            BackfireEvt ev;
            ev.car = car->index;
            ev.x = 1.0f;
            ev.engineRpm = car->engineRpm;
            ev.mode = -1;
            AppendPhysMsg(kPhysMsgBackfire, &ev, sizeof(ev));
        }
    }
    car->smoothed_throttle = Lerp(car->throttleInput, car->smoothed_throttle, 0.99f);
    // Self-right overturned cars and damp angular velocity while settling from a jump.
    f32 airLift = 0.0f;
    int still;
    if (!(GetPhysicsRaceOpts()->type & 0x4000)) {
        still = NearZero(car->damage);
    } else {
        still = !NearZero(car->damage - 1.0f);
    }
    if (!NearZero(car->spinout_time_left)) {
        still = 0;
    }
    if (still && (car->type != 'PCAR' || car->src->v14())) {
        if (car->groundedWheels <= 2 && car->mtx.rot.y.y < 0.35f) {
            if (car->groundedWheels == 0 || !(FAbs(car->self_right_time) <= FLT_EPSILON) || car->mtx.rot.y.y < 0.0f) {
                car->self_right_time += kFrameTime;
                f32 speed = car->speed;
                if (speed < 8.0f) {
                    car->self_right_time += 1.5f * kFrameTime;
                }
            } else {
                car->self_right_time = 0.0f;
            }
        } else {
            car->self_right_time = 0.0f;
        }
        if (!(car->self_right_time < 3.0f)) {
            if (car->mtx.rot.y.y > 0.5f) {
                car->self_right_time = 0.0f;
            } else if (!(FAbs(car->mtx.rot.z.y) > 0.5f)) {
                f32 side = -car->mtx.rot.x.y;
                if (FAbs(side) < 0.01f) {
                    side = 0.1f;
                }
                RVec3 axis;
                ScaleVector(&axis, car->mtx.rot.z, side);
                f32 m = car->mass;
                f32 k = m * kGravity * 30.0f * 0.305f;
                RVec3 t;
                ScaleVector(&t, axis, k);
                f32 spin = 5.0f * (PSVECDotProduct(&car->avel, &axis) - 1.5f);
                f32 damp = 1.0f - Clamp(spin, 0.0f, 1.0f);
                ScaleVector(&t, t, damp);
                car->AddTorque(t);
            }
        }
    }
    if (car->groundedWheels == 0) {
        car->landing_settle_frame = 7;
    } else if (car->groundedWheels >= 3) {
        car->landing_settle_frame = 0;
        car->jump_boost_pending = 0;
        car->jump_boost_active = 0;
    } else if (car->landing_settle_frame == 0 && car->groundedWheels < 3) {
        car->landing_settle_frame = 1;
    }
    if (car->landing_settle_frame >= 1 && car->landing_settle_frame <= 6) {
        RVec3 t;
        ScaleVec(&t, &car->avel, -10000.0f);
        if (NearZero(car->spinout_time_left)) {
            car->AddTorque(t);
        }
        car->landing_settle_frame = car->landing_settle_frame + 1;
    }
    // Smooth ground normal, evaluate stunt landings, and apply landing impact forces.
    RVec3 a;
    RVec3 b;
    RVec3 up;
    SubtractVec3(&a, car->wheels[0].plane.ground, car->wheels[3].plane.ground);
    SubtractVec3(&b, car->wheels[1].plane.ground, car->wheels[2].plane.ground);
    PSVECCrossProduct(&a, &b, &up);
    car->ground_normal = RVec3(Lerp(car->ground_normal.x, up.x, 0.05f), Lerp(car->ground_normal.y, up.y, 0.05f),
                               Lerp(car->ground_normal.z, up.z, 0.05f));
    f32 len = PSVECMag(&car->ground_normal);
    if (len > 0.01f) {
        f32 inv = 1.0f / len;
        ScaleVector(&car->ground_normal, car->ground_normal, inv);
    } else {
        car->ground_normal.x = 0.0f;
        car->ground_normal.y = 1.0f;
        car->ground_normal.z = 0.0f;
    }
    f32 dn;
    if (car->bad_landing_bounce_time > 0.001f && (dn = PSVECDotProduct(&car->ground_normal, &car->vel)) > 0.001f &&
        dn < Mph(10.0f) && car->groundedWheels > 0) {
        f32 k = (Mph(10.0f) - dn) * car->Mass() / kFrameTime;
        RVec3 f;
        ScaleVector(&f, car->ground_normal, k);
        car->AddForceAt(f, car->mtx.pos);
    }

    // Track bad landing, hard impact, and sunk-in-water recovery flags.
    int bad;
    int hard;
    int sunk;
    u32 jump;
    u32 ramp;
    ramp = (GetPhysicsRaceOpts()->type >> 20) & 1;
    jump = (GetPhysicsRaceOpts()->type >> 21) & 1;
    bool stunt = ramp || jump;
    if (stunt && car->groundedWheels && car->airTime > 0.35f) {
        f32 sink = -PSVECDotProduct(&car->ground_normal, &car->vel);
        f32 lim = LerpRange(2.9f, 3.0f, landingTune.tiltLimitShort, landingTune.tiltLimitLong, car->airTime);
        if (jump) {
            lim = driveTune.tiltLimit;
        }
        ValVec3 dir = car->vel;
        f32 inv = 1.0f / MaxF(1.0f, PSVECMag(&car->vel));
        ScaleVector(&dir, dir, inv);
        f32 into = -PSVECDotProduct(&dir, &car->ground_normal);
        RVec3 slope;
        RVec3 ahead;
        RVec3 behind;
        AddScaledVec3(&ahead, car->mtx.pos, car->vel, 0.5f);
        AddScaledVec3(&behind, car->mtx.pos, car->vel, -2.0f);
        ahead.y = GetGroundHeightKeepHint(car->hint, ahead.x, ahead.z);
        behind.y = GetGroundHeightKeepHint(car->hint, behind.x, behind.z);
        SubtractVec3(&slope, ahead, behind);
        inv = 1.0f / MaxF(0.01f, PSVECMag(&slope));
        ScaleVector(&slope, slope, inv);
        f32 flat = PSVECDotProduct(&slope, &car->ground_normal);
        int smooth = 0;
        if (0.5f * (flat / -0.2f + into / 0.4f) > 1.0f && gCarHardLandingEnabled) {
            smooth = 1;
        }
        f32 tilt = PSVECDotProduct(&car->ground_normal, &car->mtx.rot.y);
        bad = 0;
        hard = 0;
        if (!smooth && tilt > lim && car->airTime > landingTune.minAirTime) {
            hard = 1;
        }
        if (hard && sink < landingTune.maxSink) {
            bad = 1;
        }
        if (!IsOverWater(car->mtx.pos)) {
            if (ramp) {
                if (tilt < 0.9f && car->airTime > 0.5f) {
                    if (!(FAbs(gBadLandingBounceTime) <= FLT_EPSILON)) {
                        car->car_sound->PlayBadLand();
                    }
                    car->bad_landing_bounce_time = gBadLandingBounceTime;
                    AwardBetaCar(car->index, kAwardBadLanding, 0.9f - tilt);
                } else if (bad && NearZero(car->damage)) {
                    car->driveBoostActive = 0;
                    f32 b2;
                    f32 boost = landingTune.maxBoostTime;
                    b2 = car->look.boost_duration_factor * GetLandingBoostTime() +
                         car->airTime * GetLandingAirTimeBoostFactor();
                    boost = MinF(b2, boost);
                    car->boostTime = car->setupA.jbTime * boost;
                    AwardBetaCar(car->index, kAwardGoodLanding, sink);
                    TutorialEvent(2, car->index, 0);
                    car->car_sound->PlayNiceLand();
                } else {
                    car->car_sound->Land(sink);
                }
            }
            if (jump && HasCarReachedJumpAirTime(car) && IsCarInBoostArea(car->index)) {
                AwardBetaCar(car->index, kAwardBoostAreaJump, 0.0f);
                if (bad) {
                    AwardBetaCar(car->index, kAwardGoodLanding, sink);
                }
            }
        }
    }
    if (car->airTime > 0.35f) {
        f32 sink = -PSVECDotProduct(&car->ground_normal, &car->vel);
        if (sink > Mph(30.0f) &&
            (car->mtx.pos.y - car->wheels[3].plane.ground.y - 4.0f * (kFrameTime * sink) < 0.0f ||
             car->groundedWheels)) {
            f32 ex = MaxF(sink - Mph(30.0f), 0.0f);
            f32 k = ex * car->mass / kFrameTime;
            RVec3 f;
            ScaleVector(&f, car->ground_normal, k);
            car->AddForceAt(f, car->mtx.pos);
        }
    }
    if (car->groundedWheels && car->airTime > 0.35f) {
        ValVec3 right = car->mtx.rot.x;
        f32 slide = -PSVECDotProduct(&right, &car->vel);
        f32 t = Clamp(InvLerp(0.35f, 1.5f, car->airTime), 0.0f, 1.0f);
        f32 lt = Lerp(0.0f, 0.5f, t);
        f32 d;
        if (slide > 0.0f) {
            d = MaxF(slide - Mph(5.0f), 0.0f);
        } else {
            d = MinF(Mph(5.0f) + slide, 0.0f);
        }
        // Lateral tire grip impulse scaled by vehicle mass.
        f32 lateralGain = lt * d;
        f32 mass2 = car->mass;
        f32 k = lateralGain * mass2 / kFrameTime;
        RVec3 f;
        ScaleVector(&f, right, k);
        f32 n = -PSVECDotProduct(&car->ground_normal, &f);
        AddScaledVec3(&f, f, car->ground_normal, n);
        car->AddForceAt(f, car->mtx.pos);
    }
    // Apply airborne pitch/roll torque, jump boost, stall, and glide speed control.
    if (NearZero(car->damage) && car->airTime > 0.15f &&
        NearZero(car->spinout_time_left)) {
        f32 stall = MinF(1.0f, 10.0f * car->stallTime);
        const f32 inputPitch = car->pitchInput;
        f32 pitch = inputPitch + 0.75f * stall * GetRandomFloatInRange(4, -1.0f, 1.0f);
        f32 roll = car->RollInput();
        ValVec3 fl = car->vel;
        fl.y = 0.0f;
        f32 m = MaxF(1.0f, PSVECMag(&fl));
        f32 inv = 1.0f / m;
        ScaleVector(&fl, fl, inv);
        if (PSVECDotProduct(&fl, &car->mtx.rot.z) < -0.2f) {
            ScaleVector(&fl, fl, -1.0f);
        }
        f32 nose = PSVECDotProduct(&fl, &car->mtx.rot.y);
        f32 wantP = DesiredNose(pitch, nose);
        f32 wantR = -roll - car->mtx.rot.x.y * (1.0f - FAbs(car->mtx.rot.z.y));
        f32 wp = PSVECDotProduct(&car->avel, RightOf(car));
        f32 wr = PSVECDotProduct(&car->avel, &car->mtx.rot.z);
        f32 gainP = car->remote_air_control ? 1.0f : 0.25f;
        f32 gainR = car->remote_air_control ? 1.0f : 0.25f;
        f32 lead = 5.0f * LerpRange(0.15f, 0.5f, 0.0f, 0.5f, car->airTime);
        if (!car->remote_air_control) {
            lead = 0.0f;
        }
        f32 tp = gainP * (car->inertia.x * ((wantP - wp) + lead * (pitch - nose))) / kFrameTime;
        RVec3 t;
        ScaleVector(&t, car->mtx.rot.x, tp);
        f32 tr = gainR * (car->inertia.z * (wantR - wr)) / kFrameTime;
        AddScaledVec3(&t, t, car->mtx.rot.z, tr);
        car->AddTorque(t);
    }
    if (car->landing_settle_frame == 7) {
        RVec3 side;
        CalculateVectorCrossProduct(&side, RVec3(0.0f, 1.0f, 0.0f), car->mtx.rot.z);
        side.y = 0.0f;
        // Sideways damping impulse opposing lateral slide.
        f32 sideSpeed = -PSVECDotProduct(&car->vel, &side);
        f32 sideMass = car->mass;
        f32 k = 0.5f * (sideSpeed * sideMass);
        RVec3 f;
        ScaleVector(&f, side, k);
        car->AddForceAt(f, car->mtx.pos);
    }
    f32 stalled = car->stallTime;
    car->stallTime = 0.0f;
    if (car->landing_settle_frame == 7) {
        if (!car->jump_boost_pending && car->boostHeld && car->boostHeldTime < 0.15f && car->airTime >= -0.1f &&
            car->airTime <= 0.25f && car->speed > 20.0f) {
            car->jump_boost_pending = 1;
        }
        if (car->jump_boost_pending && car->airTime >= 0.3f) {
            car->jump_boost_pending = 0;
            if (car->vel.y > Mph(5.0f) &&
                FAbs(car->overheatTime) <= FLT_EPSILON && NearZero(car->damage)) {
                car->jump_boost_active = 1;
                s32 id = car->index;
                AppendPhysEvent(13, &id, 4);
                car->car_sound->PlayTurboTap();
                AwardBetaCar(car->index, 6, 0.0f);
                TutorialEvent(1, car->index, 0);
                car->AddImpulse(1.0f, RVec3(0.0f, 10.0f * car->Mass(), 0.0f), car->mtx.pos);
            }
        }
        f32 top = Mph(GetCarTopSpeed(car));
        car->air_speed = MinF(car->air_speed, 0.9f * top);
        f32 flat = sqrt(Sq(car->vel.x) + Sq(car->vel.z));
        int nosedive = 0;
        f32 dive = -car->pitchInput;
        if (gEnableStalling && car->type == 'PCAR' && dive > 0.0f && dive > 0.9f) {
            car->stallTime = MinF(kFrameTime + stalled, 1.0f);
            dive = LerpRange(0.5f, 1.0f, 0.9f, -0.5f, car->stallTime);
            nosedive = 1;
        }
        f32 lean = Clamp(6.0f * dive, -1.0f, 1.0f);
        if (car->airTime > 1.0f) {
            StuntPowerEv ev;
            ev.index = car->index;
            ev.power = lean;
            ev.hold = nosedive;
            AppendPhysMsg(kPhysMsgStuntPower, &ev, sizeof(ev));
        }
        f32 target;
        if (lean < 0.0f) {
            target = LerpRange(0.0f, -0.35f, car->air_speed, 0.9f * car->air_speed, lean);
            airLift = airLift + gCarGlideLiftGain * -lean;
        } else {
            target = LerpRange(0.0f, 0.35f, car->air_speed, MinF(1.1f * car->air_speed, top), lean);
        }
        target -= Mph(20.0f) * car->brake_input;
        f32 want = target;
        ValVec3 dir = car->vel;
        dir.y = 0.0f;
        f32 m = MaxF(0.01f, PSVECMag(&dir));
        f32 inv = 1.0f / m;
        ScaleVector(&dir, dir, inv);
        f32 forceScale = want < flat ? 1.0f + 4.0f * car->brake_input : 1.0f;
        // Airborne speed-correction impulse (stronger while braking).
        f32 speedError = want - flat;
        f32 glideMass = car->mass;
        f32 k = forceScale * (speedError * glideMass);
        RVec3 f;
        ScaleVector(&f, dir, k);
        car->AddForceAt(f, car->mtx.pos);
    }
    // Handle terrain-morph launches, boost/air timers, and water sink buoyancy.
    if (car->type == 'PCAR') {
        f32 x = car->mtx.pos.x;
        f32 z = car->mtx.pos.z;
        f32 floor = MaxF(0.0f, GetTerrainMorphSpeedAt(car->hint, car->mtx.pos.x, car->mtx.pos.z));
        car->terrain_launch_time = MaxF(0.0f, car->terrain_launch_time - 2.0f * kFrameTime);
        int high = floor > Mph(15.0f);
        if (high) {
            RVec3 f;
            if (car->mtx.pos.y - 0.915f < GetHeightfieldHeight(&f, x, z) && car->vel.y < floor) {
                f32 push = 2.5f * kGravity + (floor - car->vel.y);
                f.y = push * car->mass / kFrameTime;
                f.x = 0.0f;
                f.z = 0.0f;
                car->AddForceAt(f, car->mtx.pos);
                DebugPrint("%d: terrain morph pants-kick: %.2f MPH, terr %.2f MPH", gPhysicsFrame, push / Mph(1.0f),
                           floor / Mph(1.0f));
                if (FAbs(car->terrain_launch_time) <= FLT_EPSILON) {
                    AwardBetaCar(car->index, 8, 0.0f);
                }
                car->terrain_launch_time = 1.0f;
            }
            if (!(FAbs(car->terrain_launch_time) <= FLT_EPSILON)) {
                car->terrain_launch_time = 1.0f;
            }
        } else if (!(FAbs(car->terrain_launch_time) <= FLT_EPSILON)) {
            if (car->vel.y > Mph(2.0f)) {
                car->terrain_launch_time = 1.0f;
            }
            if (car->groundedWheels == 4 || !NearZero(car->damage)) {
                car->terrain_launch_time = 0.0f;
            }
        }
    }
    if (car->boostTime > FLT_EPSILON && !car->driveBoostActive && car->airTime < 0.1f &&
        car->speed > Mph(10.0f)) {
        s32 id = car->index;
        AppendPhysMsg(14, &id, 4);
    }
    car->overheatTime = MaxF(0.0f, car->overheatTime - kFrameTime);
    car->bad_landing_bounce_time = MaxF(0.0f, car->bad_landing_bounce_time - kFrameTime);
    car->boostTime = MaxF(-3.0f, car->boostTime - kFrameTime);
    if (car->turboTimeLeft > FLT_EPSILON) {
        car->boostTime = MaxF(car->boostTime, car->turboTimeLeft);
        car->turboTimeLeft = MaxF(car->turboTimeLeft - kFrameTime, 0.0f);
        if (!GetBetaMeterTotal(car->index)) {
            s32 id = car->index;
            AppendPhysMsg(16, &id, 4);
        }
    }
    if (car->groundedWheels > 0 && car->airTime > 0.75f && gHeatMode && car->def.type == kCarPlayer) {
        TryShowPopup(5, 1);
    }
    if (car->groundedWheels == 0) {
        car->airTime += kFrameTime;
    } else {
        car->airTime = 0.0f;
        sqrt(Sq(car->vel.x) + Sq(car->vel.z));
        car->air_speed = car->speed;
    }
    sunk = 0;
    if (HasWater()) {
        sunk = 1;
        for (int i = 0; i < 4; i++) {
            CbWheel c = car->wheels[i];
            RVec3 pt;
            TransformPointByMtx(&pt, c.local, &car->mtx);
            if (pt.y > GetWaterHeight()) {
                sunk = 0;
                break;
            }
        }
    }
    if (sunk) {
        car->overheatTime = 0.0f;
    }
    int deep = 0;
    if (HasWater() && car->mtx.pos.y < 0.25f + GetWaterHeight()) {
        deep = 1;
    }
    if (car->timeInWater > 0.01f || (car->groundedWheels > 0 && IsOverWater(car->mtx.pos) && deep)) {
        if (FAbs(car->timeInWater) <= FLT_EPSILON) {
            car->car_sound->PlayWaterSink();
            if (NearZero(car->damage)) {
                CrashCar(car);
            }
        }
        f32 k = -2.0f * car->Mass();
        RVec3 f;
        car->timeInWater += kFrameTime;
        ScaleVector(&f, car->vel, k);
        car->AddForceAt(f, car->mtx.pos);
        f32 surf = 0.35f + GetWaterHeight();
        f32 grow = LerpRange(0.7f, 1.5f, 1.0f, 0.2f, car->timeInWater);
        RVec3 front;
        AddScaledVec3(&front, car->mtx.pos, car->mtx.rot.z, 2.0f);
        f32 lf = LerpRange(surf, surf - 0.4f, 0.0f, 1.0f, front.y);
        f32 liftF = LerpRange(0.0f, 0.3f, 0.2f, 1.0f, car->timeInWater);
        liftF *= 0.5f * grow;
        f32 pushF = lf * liftF;
        pushF *= car->Mass();
        pushF /= kFrameTime;
        RVec3 ff(0.0f, pushF, 0.0f);
        car->AddForceAt(ff, front);
        RVec3 back;
        AddScaledVec3(&back, car->mtx.pos, car->mtx.rot.z, -2.0f);
        f32 lb = LerpRange(surf, surf - 0.4f, 0.0f, 1.0f, back.y);
        f32 liftB = LerpRange(0.2f, 0.8f, 0.1f, 1.0f, car->timeInWater);
        liftB *= 0.3f * grow;
        f32 pushB = lb * liftB;
        pushB *= car->Mass();
        pushB /= kFrameTime;
        RVec3 fb(0.0f, pushB, 0.0f);
        car->AddForceAt(fb, back);
    } else {
        car->timeInWater = 0.0f;
    }
    // Update engine heat, boost overheating, non-boost speed drag, and rumble level.
    f32 cool;
    if (car->airTime < 0.4f) {
        if (sunk) {
            cool = heatTune.fadeRateSunk;
        } else {
            cool = heatTune.fadeRateGround;
        }
    } else {
        cool = heatTune.fadeRateAir;
    }
    car->engineHeat = MaxF(0.0f, car->engineHeat - kFrameTime * cool);
    car->usingBoost = 0;
    if (gHeatMode) {
        if (!NearZero(car->damage) && car->type == 'PCAR') {
            car->engineHeat = MinF(car->engineHeat, heatTune.damagedHeatCap);
        }
        if (car->boostTime < 0.1f && car->boostHeld && car->airTime < 0.2f &&
            car->engineHeat < 1.001f && car->overheatTime < 0.001f &&
            NearZero(car->damage)) {
            car->engineHeat =
                MinF(1.0f, car->engineHeat +
                               kFrameTime * (car->setupA.ebHeat * (heatTune.burnRate * car->look.boost_heat_factor)));
            car->usingBoost = 1;
        }
        if (car->groundedWheels >= 3) {
            int boosting = 1;
            if (!car->IsBoosting() && !car->usingBoost) {
                boosting = 0;
            }
            if (!boosting || !car->OnGas()) {
                if (car->speed > car->speed_limit) {
                    f32 over = LerpRange(car->speed_limit, Mph(5.0f) + car->speed_limit, 0.0f, 1.0f, car->speed);
                    f32 k = heatTune.nonboostSlowdown * (kGravity * (-over * car->Mass())) / car->speed;
                    RVec3 f;
                    ScaleVector(&f, car->vel, k);
                    if (car->type == 'PCAR') {
                        car->AddForceAt(f, car->mtx.pos);
                    }
                }
            }
        }
        if (car->engineHeat > 0.99f && car->overheatTime < 0.01f) {
            car->engineHeat = heatTune.heatAfterOverheat;
            car->overheatTime = heatTune.overheatTime;
            TryShowPopup(6, 1);
            car->car_sound->PlayOverheatStart();
        }
    }
    f32 vol = GetCarRumbleLevel(car->index);
    bool loud = car->OnGas() && car->IsBoosting();
    f32 want = loud ? 1.0f : 0.0f;
    f32 dvc = Clamp(want - vol, -2.0f * kFrameTime, 2.0f * kFrameTime);
    SetCarRumbleLevel(car->index, vol + dvc);
    // Apply yaw/air-spin trick torque, pitch-scaled air gravity, stuck state, and squish.
    int trick = 0;
    if (NearZero(car->damage) && NearZero(car->spinout_time_left)) {
        f32 yaw = (1.0f / 3.0f) * (car->forwardSpeed * (car->steerAmount * car->wheel_lock));
        f32 sp = PSVECMag(&car->vel);
        f32 m = MaxF(sp, 1.0f);
        RVec3 t;
        RVec3 dir;
        f32 inv = 1.0f / m;
        ScaleVector(&dir, car->vel, inv);
        if (car->remote_air_control) {
            RVec3 d2;
            d2.y = 0.25f * dir.y;
            d2.x = dir.x;
            d2.z = dir.z;
            RVec3 side;
            PSVECCrossProduct(&d2, &car->mtx.rot.z, &side);
            f32 g = GetCarGear(car) < 0 ? 0.0f : 1.0f;
            f32 st = car->steerAmount * g;
            f32 lat = PSVECDotProduct(&side, &car->mtx.rot.y);
            f32 want = 3.0f * (20.0f * (0.6f * st - lat));
            f32 t = Ramp(car->speed, Mph(50.0f), Mph(160.0f));
            yaw = Lerp(yaw, want, t);
        }
        f32 now = PhysicsTime();
        if (car->air_spin_direction == 0 && car->air_spin_count > 0 &&
            (now - car->spin_end_time > 0.6f || car->airTime < 0.1f)) {
            AwardBetaCar(car->index, 7, (f32)car->air_spin_count);
            car->air_spin_count = 0;
            trick = 1;
        }
        if (car->airTime < 0.5f) {
            car->air_spin_chain_direction = 0;
            if (car->air_spin_direction) {
                car->air_spin_direction = 0;
                if (car->air_spin_count > 1) {
                    AwardBetaCar(car->index, 7, (f32)(car->air_spin_count - 1));
                    trick = 1;
                }
            }
            car->air_spin_count = 0;
        }
        if (car->air_spin_direction) {
            StuntSparkEv ev;
            ev.index = car->index;
            ev.flip = car->air_spin_direction == 1;
            AppendPhysMsg(kPhysMsgStuntSpark, &ev, sizeof(ev));
        }
        if (gEnableAirSpin && car->type == 'PCAR' && car->airTime > 0.5f && car->speed > Mph(30.0f) &&
            !car->air_spin_direction) {
            int held = 0;
            if (car->brake_input > 0.2f && car->boostHeld) {
                held = 1;
            }
            if (car->steerAmount < -0.75f) {
                car->spin_left_input_time = now;
            }
            if (car->steerAmount > 0.75f) {
                car->spin_right_input_time = now;
            }
            if (!held) {
                car->spin_buttons_release_time = now;
            }
            if (car->air_spin_count == 0 && !held) {
                car->spin_left_input_time = -1000.0f;
                car->spin_right_input_time = -1000.0f;
            }
            // Compare left and right spin-input timestamps to detect alternating spin triggers.
            f32 gap = AbsFloat(car->spin_left_input_time - car->spin_right_input_time);
            f32 earliestSpin = MinF(car->spin_left_input_time, car->spin_right_input_time);
            int side = car->spin_left_input_time > car->spin_right_input_time ? 1 : 2;
            if (gap < 0.6f && now - earliestSpin < 1.0f && held &&
                (car->air_spin_chain_direction == 0 || side == car->air_spin_chain_direction)) {
                car->air_spin_direction = side;
                car->air_spin_chain_direction = side;
                car->spin_passed_half_turn = 0;
                f32 spin = PSVECDotProduct(&car->avel, &car->mtx.rot.y);
                f32 sgn = car->air_spin_direction == 1 ? -1.0f : 1.0f;
                if (sgn * spin < -0.1f && car->air_spin_count == 0) {
                    car->air_spin_direction = 0;
                } else {
                    car->spin_left_input_time = now;
                    car->spin_right_input_time = 0.0f;
                    car->air_spin_count = car->air_spin_count + 1;
                }
            }
        } else {
            if (car->air_spin_direction) {
                f32 sgn = car->air_spin_direction == 1 ? -1.0f : 1.0f;
                yaw = (10.0f * (2.0f * M_PI)) * sgn;
                ValVec3 fwd = car->mtx.rot.z;
                fwd.y = 0.0f;
                ValVec3 v = dir;
                v.y = 0.0f;
                int behind = PSVECDotProduct(&fwd, &v) < 0.0f;
                if (behind) {
                    car->spin_passed_half_turn = 1;
                }
                if (!behind && car->spin_passed_half_turn) {
                    car->air_spin_direction = 0;
                    car->spin_left_input_time = 0.0f;
                    car->spin_right_input_time = 0.0f;
                    car->spin_end_time = now;
                }
            }
        }
        f32 spin = PSVECDotProduct(&car->avel, &car->mtx.rot.y);
        f32 sk = LerpRange(Mph(15.0f), Mph(70.0f), 1.0f, 0.1f, car->speed);
        f32 e = car->scale;
        f32 m2 = 30000.0f * Sq(e);
        f32 lt = LerpRange(0.1f, 0.3f, 1.0f, 0.2f, car->airTime);
        f32 k = m2 * lt * (yaw * sk - spin);
        ScaleVector(&t, car->mtx.rot.y, k);
        car->AddTorque(t);
    }
    int spins = car->air_spin_count - (car->air_spin_direction != 0);
    if (spins > 0 && !trick) {
        AwardBetaCar(car->index, 9, (f32)spins);
    }
    if (car->groundedWheels < 3) {
        f32 grav = car->gravity_boost;
        f32 gravUp = car->down_gravity_boost;
        if (car->groundedWheels == 0) {
            f32 pitch = car->pitchInput;
            if (pitch < -0.01f) {
                f32 ap = AbsFloat(pitch);
                grav = Lerp(grav, 0.5f * grav, ap);
                gravUp = Lerp(gravUp, 0.5f * gravUp, ap);
            } else if (pitch > 0.01f) {
                f32 ap = AbsFloat(pitch);
                grav = Lerp(grav, 0.5f + grav, ap);
                gravUp = Lerp(gravUp, 0.5f + gravUp, ap);
            }
        }
        if (!car->jump_boost_active && car->airTime >= 0.3f) {
            f32 s = Lerp(1.0f, gAirGravityScale, car->air_gravity_blend);
            grav = grav * s;
            gravUp = gravUp * s;
        }
        airLift = airLift + (car->vel.y > 0.0f ? grav : gravUp);
        car->AddForceAt(RVec3(0.0f, airLift * (kGravity * -car->mass), 0.0f), car->mtx.pos);
        car->air_gravity = kGravity * (1.0f + airLift);
    }
    car->target_light_scale = GetTerrainCarLightScale(*car->hint, car->mtx.pos.x, car->mtx.pos.z);
    car->light_scale = Lerp(car->light_scale, car->target_light_scale, 0.1f);
    f32 speed = car->speed;
    if (speed < 0.5f && car->drive_throttle < 0.1f && car->brake_input > 0.9f) {
        car->stuckTime += kFrameTime;
    } else {
        car->stuckTime = 0.0f;
    }
    u32 stuck = car->stuckTime > 2.0f;
    if (stuck != car->stuck) {
        car->stuck = stuck;
        SetMassListFlag(car->index, stuck);
    }
    if (car->squishy) {
        RVec3 a;
        ScaleVec(&a, &car->squish_offset, -30.0f);
        AddScaledVec3(&a, a, car->squish_velocity, -3.0f);
        if (car->groundedWheels > 0) {
            f32 s = car->RollInput();
            car->squish_pitch_input = car->pitchInput;
            a.x = a.x + 2.0f * s;
        }
        a.y = a.y + 10.0f * car->squish_pitch_input * (1.0f - Sq(car->steerAmount));
        RVec3 acc;
        MulVecT(&acc, &car->accel, &car->mtx.rot);
        AddScaledVec3(&a, a, acc, -0.02f);
        AddScaledVec3(&car->squish_velocity, car->squish_velocity, a, kFrameTime);
        AddScaledVec3(&car->squish_offset, car->squish_offset, car->squish_velocity, kFrameTime);
        if (car->squish_pitch_input > 0.3f) {
            f32 k = 2.0f * (kGravity * (car->squish_velocity.y * car->mass));
            RVec3 f;
            ScaleVector(&f, car->mtx.rot.y, k);
            car->AddForceAt(f, car->mtx.pos);
        }
    }
}

void CarBody::PostStep(void) {
    UpdateFlappingParts(this); }

static inline void ReadWheelVector(GVec4& dst, MVec4 s) {
    RVec3 p(s.x, s.y, s.z);
    dst.Set(p.x, p.y, p.z, s.W());
}

// One physics step for every live car: run each body's pre-step (PreStepCarBody), feed contacts, accumulated forces
// and the body state into the solver records, step the solver, then per car apply drag, boost, lift and
// air-control forces, read the solved pose and velocities back, rebuild the four wheels' contact state, and work
// out the throttle/brake/steer limits (water, offroad, airborne, boost) before the drive model update.
void StepCarBodies(void) {
    MassSet* mass;
    ContactSet* contact;
    CrossSet* cross;
    CxEntry* cx;
    s32 n;
    s32 i;
    // Update drivers, pre-step cars, push forces/state to the solver, and step it.
    UpdatePlayerCarControls();
    if (IsInterludePlaying() == 0) {
        UpdateAiDriversHook();
    }
    UpdateInterludeAiOrders();
    GetGameMode()->PreStepCars();
    n = 0;
    GetMassListArrays(&mass, &contact, &cross, &cx, &n);
    for (i = 0; i < n; i++) {
        CarBody* car;
        car = gCarBodies[i];
        MassSet* m = &mass[i];
        PreStepCarBody(car);
        car->ground_collision_enabled = 1;
        if (car->mtx.rot.y.y < 0.0f) {
            Corner* c;
            for (c = car->contacts; c; c = c->next) {
                c->Hit(car);
            }
        }
        RVec3 f;
        RVec3 t;
        car->Flush(&f, &t);
        if (car->stuck) {
            f.x = 0.0f;
            f.y = 0.0f;
            f.z = 0.0f;
            t.x = 0.0f;
            t.y = 0.0f;
            t.z = 0.0f;
        }
        RVec3 F(m->force_accumulator.x, m->force_accumulator.y, m->force_accumulator.z);
        RVec3 T(m->torque_accumulator.x, m->torque_accumulator.y, m->torque_accumulator.z);
        F += f;
        T += t;
        m->force_accumulator = F;
        m->torque_accumulator = T;
        if (PSVECDotProduct(&car->avel, &car->avel) > 100.0f) {
            PSVECNormalize(&car->avel, &car->avel);
            ScaleVec(&car->avel, &car->avel, 10.0f);
        }
        m->pos = car->mtx.pos;
        m->vel = car->vel;
        m->angular_velocity = car->avel;
    }
    PostUpdateAllCars();
    for (i = 0; i < n; i++) {
        MassSet* m;
        f32 lim;
        int wh;
        f32 bk2;
        f32 air;
        CarBody* car;
        int off;
        car = gCarBodies[i];
        SurfType* st;
        m = &mass[i];
        ContactSet* c = &contact[i];
        CrossSet* x;
        CxEntry* e;
        int grounded;
        f32 airK;
        f32 hold;
        f32 slide;
        int surf;
        f32 s6;
        int landing;
        int wet2;
        f32 cut;
        f32 s;
        x = &cross[i];
        e = &cx[i];
        // Compute surface grip/slip and apply grounded drag, boost, and brake forces.
        GVec4 grip4 = GVec4(x->base_tyre_force_fit);
        f32 lb = 0.0f;  // the low-speed weight's lower bound
        air = Clamp(1.0f - car->speed, lb, 1.0f);
        f32 ds;
        f32 grip;
        airK = AddScaledF(1.0f, air, 3.0f);
        surf = 0;
        for (int k = 0; k < 4; k++) {
            surf = e->surface[k] > surf ? e->surface[k] : surf;
        }
        f32 wet;
        f32 hb;
        st = GetSurfType(surf);
        f32 bk;
        if (!NearZero(car->spinout_time_left)) {
            wet = LerpRange(0.25f, 0.5f, 0.1f, 1.0f, 4.0f - car->spinout_time_left);
        } else {
            wet = 1.0f;
        }
        f32 slip;
        grip = st->grip * wet;
        slip = st->slip * wet;
        f32 gas;
        f32 steerK;
        landing = 0;
        if (PhysicsTime() - car->last_hit_time < 0.5f && car->speed < Mph(20.0f)) {
            landing = 1;
        }
        if (car->groundedWheels >= 3 && !landing) {
            f32 k;
            f32 drag;
            f32 speed = PSVECMag(&car->vel);
            speed = MaxF(speed, 1.0f);
            drag = kGravity * (-st->drag * car->Mass()) / speed;
            RVec3 force;
            ScaleVector(&force, car->vel, drag);
            GetPhysicsRaceOpts();
            f32 top = Mph(GetCarTopSpeed(car));
            if (car->IsBoosting() && car->speed < top && car->brake_input < 0.1f &&
                GetCarGear(car) > 0) {
                f32 weightScale = kGravity * GetCarBoostStrength(car);
                f32 k = weightScale * (car->throttleInput * car->Mass());
                AddScaledVec3(&force, force, car->mtx.rot.z, k);
            }
            if (car->boost > 0.01f && GetCarGear(car) > 0 && car->brake_input < 0.1f &&
                car->throttleInput > 0.5f) {
                f32 k = kGravity * (gExtraSpeedBoostTuning[1] * (car->throttleInput * car->Mass()));
                AddScaledVec3(&force, force, car->mtx.rot.z, k);
            }
            if (car->boostTime > -2.0f || car->brake_input > 0.25f || car->boost > 0.01f) {
                f32 fwd = PSVECDotProduct(RightOf(car), &car->vel);
                f32 b = MaxF(2.0f + car->boostTime, car->brake_input);
                f32 k = 0.55181247f * (-fwd * car->Mass()) * Clamp(b, 0.0f, 1.0f);
                AddScaledVec3(&force, force, car->mtx.rot.x, k);
            }
            speed = PSVECMag(&car->vel);
            speed = MaxF(speed, 1.0f);
            k = kGravity * (-1.5f * car->mass) * car->brake_input / speed;
            RVec3 dv;
            ScaleVector(&dv, car->vel, k);
            AddVec3(&force, force, dv);
            if (car->usingBoost && car->speed < top) {
                f32 boost = heatTune.boostStrength * car->look.boost_strength_factor;
                boost = boost * car->setupA.ebStrength * kGravity;
                f32 hi = 0.6f * boost;
                f32 lo = 2.4f * boost;
                f32 boostScale = LerpRange(Mph(60.0f), Mph(140.0f), lo, hi, car->speed);
                k = boostScale * (car->throttleInput * car->Mass());
                AddScaledVec3(&force, force, car->mtx.rot.z, k);
            }
            car->AddForceAt(force, car->mtx.pos);
        }
        // Write updated drag, tyre force fit, and damaged-wheel wobble to the solver.
        GVec4 v = GVec4(x->drag_and_height);
        f32 brake;
        if (car->airTime > 0.25f) {
            s6 = v.w * heatTune.airDragScale;
        } else {
            s6 = v.w;
        }
        v.x = s6;  // the drag factor becomes the height: CarSetup::airDrag is lost here
        x->drag_and_height = MVec4(v.x, v.y, v.z, v.w);
        grip4.x = grip4.x * grip;
        grip4.y = grip4.y * grip;
        grip4.z = grip4.z * (airK * slip);
        grip4.w = grip4.w * (slip * airK);
        x->tyre_force_fit = MVec4(grip4.x, grip4.y, grip4.z, grip4.w);
        wh = car->damaged_wheel;
        if (wh >= 0) {
            f32 a;
            f32 b;
            a = car->wheels[wh].angle;
            f32 s1[4] = {0};
            f32 s0[4] = {0};
            s1[wh] = (a - (2.0f * M_PI)) * ((a - M_PI) * (0.09829f * a)) * DegToRad(5.0f);
            b = fmod(M_PI / 2.0f + a, 2.0f * M_PI);
            s0[wh] = -((b - (2.0f * M_PI)) * ((b - M_PI) * (0.09829f * b))) * DegToRad(5.0f);
            x->toe_offsets = MVec4(s1[0], s1[1], s1[2], s1[3]);
            x->camber_angles = MVec4(s0[0], s0[1], s0[2], s0[3]);
        }
        bool player = car->type == 'PCAR' && (((SpringCar*)car)->ctl->Flags() & 0x20);
        // Read solved pose, velocities, and accelerations back into the car body.
        ValMatrix fr;
        fr.pos.Set(m->pos.x, m->pos.y, m->pos.z);
        fr.rot.x.Set(m->rot[0].x, m->rot[0].y, m->rot[0].z);
        fr.rot.y.Set(m->rot[1].x, m->rot[1].y, m->rot[1].z);
        fr.rot.z.Set(m->rot[2].x, m->rot[2].y, m->rot[2].z);
        car->mtx = fr;
        car->Transform();
        car->SetHint(e->hint[0]);
        ValVec3 o = car->accel;
        RVec3 vel(m->vel.x, m->vel.y, m->vel.z);
        RVec3 avel(m->angular_velocity.x, m->angular_velocity.y, m->angular_velocity.z);
        f32 steer;
        f32 throttle;
        int boosting;
        f32 vmax;
        f32 out;
        // The accelerations over the last step, at 59.94 steps a second.
        ScaleVector(&car->accel, vel, kFramesPerSecond);
        ScaleVector(&car->aaccel, avel, kFramesPerSecond);
        car->accel.AddScaled(car->vel, -kFramesPerSecond);
        car->aaccel.AddScaled(car->avel, -kFramesPerSecond);
        car->vel = vel;
        car->avel = avel;
        SubtractVec3(&car->push, car->accel, o);
        GVec4 w0;
        GVec4 w1;
        GVec4 w2;
        GVec4 w3;
        GVec4 w4;
        ReadWheelVector(w0, c->wheel_angular_speeds);
        ReadWheelVector(w1, c->wheel_angles);
        ReadWheelVector(w2, c->suspension_travel);
        ReadWheelVector(w4, x->steering_limits);
        ReadWheelVector(w3, x->toe_offsets);
        GVec4 w5(x->camber_angles);
        GVec4 ctl(
            c->controls);  // never read; name unproven
        GVec4 rpm(c->engine_state);
        GVec4 w6(x->wheel_radii);
        car->engineRpm = rpm.x / (2.0f * M_PI / 60.0f);
        f32 rpmT = car->engineRpm;
        car->speed = PSVECMag(&car->vel);
        car->forwardSpeed = PSVECDotProduct(&car->vel, &car->mtx.rot.z);
        car->driven_wheel_speed = rpm.y;
        steer = car->steerAmount;
        CarGear* gear;
        // Update per-wheel speed, angle, suspension travel, steer, contact forces, slip clamp, and ground flags.
        grounded = 0;
        for (int j = 0; j < 4; j++) {
            CbWheel* w = &car->wheels[j];
            f32 wheelSpeed = w0[j];
            w->angularSpeed = wheelSpeed;
            f32 wheelRpm = wheelSpeed / (2.0f * M_PI / 60.0f);
            w->rpm = wheelRpm;
            w->angle = w1[j];
            w1[j] = fmod(2.0f * M_PI + w1[j], 2.0f * M_PI);
            w->prevSuspensionTravel = w->suspensionTravel;
            w->suspensionTravel = w2[j];
            w->steer = asin(steer * w4[j] + w3[j]);
            w->camber_angle = w5[j];
            w->contact.Set(c->wheel[j].x, c->wheel[j].y, c->wheel[j].z);
            ValVec3 force;
            force.Set(c->wheel_contact_forces[j].x, c->wheel_contact_forces[j].y, c->wheel_contact_forces[j].z);
            w->local.Set(x->wheel_anchors[j].x, x->wheel_anchors[j].y, x->wheel_anchors[j].z);
            w->local.y -= w6[j];
            u32 fl;
            f32 up = PSVECDotProduct(&force, &car->mtx.rot.z);
            V2 pl;
            pl.x = PSVECDotProduct(&force, RightOf(car));
            pl.y = up;
            w->plane.force_right = pl.x;
            w->plane.force_forward = pl.y;
            bool gr = force.y > 0.01f;
            w->grounded = gr;
            f32 comp = c->wheel_slip_state[j].W();
            if (comp > 20000.0f) {
                RVec3 zero(0.0f, 0.0f, 0.0f);
                c->wheel_slip_state[j] = zero;
                GVec4 half = GVec4(c->wheel_angular_speeds);
                half[j] *= 0.5f;
                c->wheel_angular_speeds = MVec4(half.x, half.y, half.z, half.w);
            }
            fl = w->flags & 0xE;
            if (gr) {
                f32 d = comp - 1.4f;
                grounded++;
                w->comp = MaxF(d, 0.0f);
                int sid = e->surface[j];
                w->groundH = GetGroundSurfaceType(&w->plane.ground);
                w->sound = GetSurfType(sid)->sound;
            } else {
                w->comp = 0.0f;
            }
            w->flags = fl;
        }
        car->groundedWheels = grounded;
        c->wheel_angles = MVec4(w1.x, w1.y, w1.z, w1.w);
        // Rate-limit steering and apply damage, overheat, speed, and slip cuts.
        ds = car->steerInput - car->steerAmount;
        lim = ds * car->steerAmount > 0.0f ? 7.5f * kFrameTime : 15.0f * kFrameTime;
        if (lim < ds) {
            ds = lim;
        }
        ds = MaxF(ds, -lim);
        car->steerAmount = car->steerAmount + ds;
        gear = &gCarGears[i];
        CarElem* elem = &gCarElems[i];
        f32 adjustment = gear->shift_throttle_adjustment;
        throttle = Clamp(car->throttleInput + adjustment, 0.0f, 1.0f);
        if (!(GetPhysicsRaceOpts()->type & 0x4000) && !NearZero(car->damage)) {
            throttle = 0.0f;
            car->brake_input = 1.0f;
        }
        if (car->overheatTime > 0.001f) {
            car->damage_state = 10;
            if (car->speed > Mph(heatTune.overheatTargetSpeed)) {
                car->brake_input = MaxF(car->brake_input, heatTune.overheatBraking);
                throttle = MinF(car->throttleInput, heatTune.overheatThrottle);
            }
        } else if ((GetPhysicsRaceOpts()->type & kEventEngineHeat) && car->engineHeat > 0.625f) {
            car->damage_state = 6;
        } else {
            car->damage_state = 0;
        }
        int down = car->groundedWheels >= 3;
        steerK = car->steerAmount;
        if (player) {
            f32 g = car->setupA.speedSteering;
            f32 sp;
            f32 cl;
            f32 t;
            sp = car->speed;
            if (sp > Mph(35.0f)) {
                cl = MinF(Mph(100.0f), sp);
                // The factor falls from 1 at 35 mph to 0.5 at 100 mph.
                steerK = steerK * Lerp(1.0f,
                                       (1.0f + 0.5f * Mph(35.0f) / (Mph(100.0f) - Mph(35.0f))) +
                                           (-0.5f / (Mph(100.0f) - Mph(35.0f))) * cl,
                                       g);
            }
            if (sp > 0.0f) {
                t = Clamp(Mph(sp / 20.0f), 0.0f, 1.0f);
                steerK *= 1.0f - 0.5f * t;
                steerK *= 1.0f - 0.6f * t;
            }
        }
        slide = (f32)__fabs(car->driven_wheel_speed) - 1.3f * (f32)AbsD(car->forwardSpeed) - 3.0f;
        if (0.0f > slide) {
            slide = 0.0f;
        }
        cut = 1.0f;
        if (player) {
            cut = 0.0f;
        } else {
            if (car->steerYawDamping) {
                s = 4.0f * steerK - 0.6f * car->avel.y;
                if (cut < s) {
                    s = cut;
                }
                steerK = MaxF(s, -1.0f);
            }
        }
        gas = throttle;
        if (slide > 0.0f && down) {
            gas = throttle < 1.0f - cut ? throttle : 1.0f - cut;
        }
        brake = car->clutch_engagement;
        throttle = MaxF(gas, (1.0f / 600.0f) * (1800.0f - rpmT));
        if (rpmT > elem->redline) {
            throttle = 0.0f;
        }
        hold = car->handbrake_input;
        bk = Clamp((rpmT - 1000.0f - 2000.0f * throttle) / 2000.0f, 0.0f, 1.0f);
        brake = MinF(bk, brake);
        if (car->speed > Mph(10.0f) && car->driven_wheel_speed > Mph(10.0f) + 1.6f * car->speed) {
            throttle = 0.0f;
        }
        if (!NearZero(car->spinout_time_left)) {
            throttle = 0.0f;
        }
        if ((f32)!NearZero(gear->shiftTime)) {  // a bool converted to float
            brake = 0.0f;
        }
        // Enforce surface/boost top-speed cap, push solver controls, and post-step.
        boosting = 1;
        car->requested_drive_throttle = throttle;
        vmax = car->speed_limit;
        if (!car->IsBoosting() && !car->usingBoost) {
            boosting = 0;
        }
        if (boosting && car->OnGas()) {
            vmax = Mph(GetCarTopSpeed(car)) - Mph(10.0f);
        }
        vmax += Mph(Mul(gExtraSpeedBoostTuning[0], car->boost));
        off = IsPositionOffRoad(&car->mtx.pos);
        wet2 = 0;
        if (HasWater() && car->wheels[3].plane.ground.y < GetWaterHeight()) {
            wet2 = 1;
        }
        if (wet2) {
            vmax = vmax * gWaterSpeedFactor;
        } else if (off) {
            vmax = vmax * gOffroadSpeedFactor;
        }
        if (car->speed > vmax && brake > 0.5f && car->type == 'PCAR') {
            out = 1.0f - 0.225f * (car->speed - vmax);
            if (0.0f > out) {
                out = 0.0f;
            }
            if (throttle < out) {
                out = throttle;
            }
            boosting = 1;
            if (!car->IsBoosting() && !car->usingBoost) {
                boosting = 0;
            }
            if (!boosting) {
                throttle = LerpClamped(out, throttle, 1.0f + car->boostTime);
            } else {
                throttle = out;
            }
        }
        out = throttle;
        car->drive_throttle = out;
        car->drive_brake = brake;
        GVec4 a = GVec4(x->drag_and_height);
        a.w = car->setupA.collideCmHeight - car->setupA.cmHeight;
        f32 zeroMagnitude = FAbs(car->spinout_time_left);
        int isZero = zeroMagnitude <= FLT_EPSILON;
        if (!isZero) {
            a.w *= 0.0f;
        }
        x->drag_and_height = MVec4(a.x, a.y, a.z, a.w);
        f32 wa;
        f32 gw = elem->engine_torque;
        f32 rx;
        if (rpm.x > 500.0f * (2.0f * M_PI) / 60.0f) {
            rx = rpm.x;
        } else {
            rx = 500.0f * (2.0f * M_PI) / 60.0f;
        }
        rpm.x = rx;
        rpm.w = gw;
        c->engine_state = MVec4(rpm.x, rpm.y, rpm.z, rpm.w);
        wa = gear->drive_ratio;
        c->controls = MVec4(steerK, rpmT < 9500.0f ? out : 0.0f, brake, wa);
        bk2 = car->brake_input;
        hb = 8.0f * hold;
        if (bk2 > hb) {
            hb = bk2;
        }
        c->wheel_brake_inputs = MVec4(MaxF(0.0f, bk2), MaxF(0.0f, bk2), MaxF(0.0f, hb),
                             MaxF(0.0f, hb));
        UpdateHingedParts(car);
        car->src->Update();
        car->PostStep();
    }
    MassListPostStep();
}

// After the physics step: updates the engine, tire and car sounds; after 0.5 s (counted in frames of 1 / 59.94) the
// displayed damage rises toward the damage by 0.5 / 59.94 per call (or drops to it at once when it is lower); and the
// body sway runs as a damped spring on sway_angle (force = minus the acceleration in the car's frame, minus 1.5 *
// sway_accel, 5 * sway_velocity and 100 * sway_angle), where sway_accel is that acceleration filtered by 0.95 and
// keeps only its x. Only the pitch (z) of sway_angle is limited, to between -2.5 and 15 degrees.
void CarBody::PostUpdate(void) {
    RVec3 local_accel;
    RVec3 force;
    CollVolume::PostUpdate();
    if (engineSound) {
        engineSound->Update(src->IsImpaired());
    }
    if (tireSound) {
        tireSound->Update();
    }
    if (car_sound) {
        car_sound->Update();
    }
    if (damage_display_delay < 0.5f) {
        damage_display_delay += kFrameTime;
    } else {
        display_damage = MinF(damage, 0.5f * kFrameTime + display_damage);
    }
    MulVecT(&local_accel, &accel, &mtx.rot);
    ScaleVector(&local_accel, local_accel, -1.0f);
    AddScaledVec3(&force, local_accel, sway_accel, -1.5f);
    AddScaledVec3(&force, force, sway_velocity, -5.0f);
    AddScaledVec3(&force, force, sway_angle, -100.0f);
    AddScaledVec3(&sway_velocity, sway_velocity, force, kFrameTime);
    AddScaledVec3(&sway_angle, sway_angle, sway_velocity, kFrameTime);
    ScaleVector(&sway_accel, sway_accel, 0.95f);
    AddScaledVec3(&sway_accel, sway_accel, local_accel, 1.0f - 0.95f);
    sway_accel.z = 0.0f;
    sway_accel.y = 0.0f;
    f32 hi = DegToRad(15.0f);  // pitch limits
    f32 lo = -DegToRad(2.5f);
    if (sway_angle.z < lo) {
        sway_angle.z = lo;
        sway_velocity.z = MaxF(sway_velocity.z, 0.0f);
    }
    sway_angle.z = MinF(hi, sway_angle.z);
}

void FillCarFlappingParts(CarBody* car, CarDrawState* draw_state);

// Fills this car's render snapshot (0xFA8 bytes at buf + draw_state_offset): the body pose interpolated
// two physics steps, state flags and gauges, and the four wheels (interpolated hub positions, suspension and
// spin). If a wheel sinks below its contact height, the whole body is lifted by the deepest one.
void CarBody::FillDrawState(u8* buf) {
    CarDrawState* draw_state = (CarDrawState*)(buf + this->draw_state_offset);
    memset(draw_state, 0, sizeof(CarDrawState));
    RigidBody::FillDrawState(buf);
    u16 flags = 0;
    if (this->src->IsImpaired()) {
        flags |= 0x40;
    }
    if (!NearZero(this->damage)) {
        flags |= 0x20;
    }
    // Copy the driving and damage state, then update the turbo time and model flags.
    draw_state->engine_rpm = this->engineRpm;
    draw_state->speedXZ = sqrt(Sq(vel.x) + Sq(vel.z));
    draw_state->steer_amount = this->steerAmount;
    draw_state->drive_throttle = this->drive_throttle;
    draw_state->brake_input = this->brake_input;
    draw_state->drive_brake = this->drive_brake;
    draw_state->gear = GetCarGear(this);
    draw_state->f50 = 100.0f;
    if (gBlinkNonCollidingCars && this->nAdded == 0) {
        draw_state->blink = (gPhysicsFrame & 4) ? 0.0f : 1.0f;
    } else {
        draw_state->blink = 1.0f;
    }
    draw_state->flags = flags;
    draw_state->vel.x = this->vel.x;
    draw_state->vel.y = this->vel.y;
    draw_state->vel.z = this->vel.z;
    draw_state->speed = this->speed;
    draw_state->overheat = this->overheatTime;
    draw_state->damage[0] = this->squishy ? MaxF(this->damage, 0.01f) : this->damage;
    draw_state->damage[1] = this->display_damage;
    draw_state->damage[2] = this->min_damage;
    draw_state->damage_state = this->damage_state;
    f32 turbo_time = this->turboTimeLeft;
    bool turbo = turbo_time > FLT_EPSILON;
    if (turbo) {
        draw_state->turbo_time_left = turbo_time;
    } else {
        draw_state->turbo_time_left = 0.0f;
    }
    draw_state->heat = this->engineHeat;
    draw_state->model_flags = this->model_flags;
    if (this->brake_input > 0.1f && !(flags & 0x20)) {
        draw_state->model_flags |= 0x20000000;
    } else {
        draw_state->model_flags |= 0x10000000;
    }
    draw_state->sway_angle.x = this->sway_angle.x;
    draw_state->sway_angle.y = this->sway_angle.y;
    draw_state->sway_angle.z = this->sway_angle.z;
    // Interpolate each wheel's suspension position and angle across the current physics tick, tracking max body sink.
    f32 sink = 0.0f;
    CarDrawWheel* wheels = draw_state->wheels;
    CbWheel* wheel = this->wheels;
    CarDrawWheel* draw_wheel = wheels;
    for (int i = 0; i < 4; i++) {
        ValVec3 a = wheel->local;
        a.x -= offset.x;
        a.y -= offset.y;
        a.z -= offset.z;
        ValVec3 b = a;
        a.y = a.y + wheel->suspensionTravel;
        b.y = b.y + wheel->prevSuspensionTravel;
        ValVec3 c;
        f32 priorX = b.x;
        const f32 tWheel = gPhysicsTickAlpha;
        c.Set(Lerp(priorX, a.x, tWheel), Lerp(b.y, a.y, tWheel), Lerp(b.z, a.z, tWheel));
        draw_wheel->pos.x = c.x;
        draw_wheel->pos.y = c.y;
        draw_wheel->pos.z = c.z;
        sink = MaxF(sink, c.y - wheel->compression_limit_y);
        draw_wheel->ground = wheel->plane.ground;
        draw_wheel->normal = wheel->normal;
        draw_wheel->suspensionTravel = wheel->suspensionTravel;
        draw_wheel->steer = wheel->steer;
        draw_wheel->camber_angle = wheel->camber_angle;
        draw_wheel->angular_speed = wheel->angularSpeed;
        draw_wheel->angle = wheel->angle + kFrameTime * (wheel->angularSpeed * (gPhysicsTickAlpha - 1.0f));
        draw_wheel->comp = wheel->comp;
        draw_wheel->force_right = wheel->plane.force_right;
        draw_wheel->force_forward = wheel->plane.force_forward;
        draw_wheel->v10 = wheel->v10;
        draw_wheel->f48[0] = 0.0f;
        draw_wheel->f48[3] = 0.0f;
        draw_wheel->f48[2] = 0.0f;
        draw_wheel->f48[1] = 0.0f;
        draw_wheel->f48[4] = 0.0f;
        draw_wheel->f48[5] = 0.0f;
        draw_wheel->flags = wheel->flags;
        draw_wheel->grounded = wheel->grounded;
        draw_wheel->groundH = wheel->groundH;
        wheel++;
        draw_wheel++;
    }
    draw_state->lapDist = this->src->Ideal()->travel;
    draw_state->alpha = this->light_scale;
    draw_state->scale = this->scale;
    draw_state->placement_serial = this->placement_serial;
    // Refresh damage visuals, lift the chassis and parts out of any wheel over-compression, and update flapping parts.
    UpdateCarDamageModel(this, draw_state);
    if (sink > 0.01f) {
        AddScaledVec3(&draw_state->pose.pos, draw_state->pose.pos, draw_state->pose.rot.y, sink);
        for (int i = 0; i < 4; i++) {
            wheels->pos.y = MaxF(wheels->pos.y - sink, -In(24.0f));
            wheels++;
        }
        CarDrawPart* draw_part = draw_state->parts;
        for (int i = 0; i < draw_state->nParts; i++) {
            AddScaledVec3(&draw_part->frame.pos, draw_part->frame.pos, draw_state->pose.rot.y, sink);
            draw_part++;
        }
    }
    if (mesh) {
        FillCarFlappingParts(this, draw_state);
    } else {
        draw_state->nMeshPoints = 0;
    }
}

// Collision response: scales the impulse `imp` at the world point `at` by the mass ratio of the two cars
// for a car-on-car hit (and drops it when this car is the heavier one hit from the front), by the body
// stiffness otherwise, and passes it on in centre-of-mass space when it is large enough.
void CarBody::OnImpulse(const RVec3* imp, const RVec3* at, int kind, void* other, void* by) {
    ClearCarStuck(this);
    f32 mag = PSVECMag(imp);
    int carHit = other && kind == kSurfaceCar;
    f32 scale = 1.0f;
    s32 otherId = -1;
    if (kind == kSurfaceCar && other) {
        u32 t = ((CarBody*)other)->type;
        if (t == 'CAR ' || t == 'PCAR' || t == 'ACAR' || t == 'NCAR' || t == 'TRLR') {
            otherId = ((CarBody*)other)->index;
            ValVec3 dir = *imp;
            if (mag > 0.1f) {
                PSVECNormalize(&dir, &dir);
            }
            f32 car_speed = AbsD(PSVECDotProduct(&dir, &vel));
            f32 other_speed = AbsD(PSVECDotProduct(&dir, &((CarBody*)other)->vel));
            f32 speed_delta = other_speed - car_speed;
            if (speed_delta > Mph(15.0f) && other_speed > 1.5f * car_speed) {
                scale = MinF(other_speed / MaxF(car_speed, 0.001f), 5.0f);
            } else if (speed_delta < -Mph(15.0f) && car_speed > 1.5f * other_speed) {
                scale = MaxF(other_speed / MaxF(car_speed, 0.001f), 0.2f);
                RVec3 local;
                InverseTransformPoint(&local, *at, &world);
                if (local.z < -In(20.0f) && PSVECDotProduct(imp, &world.rot.z) > 0.0f) {
                    scale = 0.0f;
                }
            }
        }
    } else if (kind == 0x6E && !other) {
    } else if (kind == 0x70 && other) {
        u32 t = ((CarBody*)other)->type;
        if (t == 'CAR ' || t == 'PCAR' || t == 'ACAR' || t == 'NCAR') {
            otherId = ((CarBody*)other)->index;
        }
    }
    ValVec3 hit = *imp;
    f32 k = damage_factor;
    if (carHit) {
        k *= scale;
    } else if (kind != 0x70) {
        k *= 0.4f * look.environment_damage_factor;
    } else {
        k *= 7.0f;
    }
    if (!(GetPhysicsRaceOpts()->type & 0x4000)) {
        k *= 10.0f;
    }
    f32 force = mag * k;
    ScaleVector(&hit, hit, k);
    if (force > Lbf(500.0f) / 3.0f) {
        const ValMatrix* m = &mtx;
        const ValVec3* com = &offset;
        ValMatrix fr;
        fr.rot = m->rot;
        TransformPointByMtx(&fr.pos, *com, m);
        // The hit point and the impulse in the frame.
        RVec3 local_point;
        InverseTransformPoint(&local_point, *at, &fr);
        RVec3 local_impulse;
        MulVecT(&local_impulse, &hit, &fr.rot);
        ApplyCarImpactDamage(this, &local_impulse, &local_point, 0, otherId, kind, (u8*)other, (PtrInt)by);
    }
}

int CanCarBeDamaged(CarBody* car) {
    if (car->type != 'TRLR') {
        DState* o = car->src->State();
        if (o && (o->mode == 1 || o->mode == 3)) {
            return 0;
        }
    }
    return GetGameMode()->CanCarBeDamaged(car->index);
}

void ClearCarStuck(CarBody* car) {
    if (car->stuck) {
        car->stuck = 0;
        SetMassListFlag(car->index, 0);
    }
    car->stuckTime = 0.0f;
}

void BuildSpringSystem(CarBody* car);

// Puts the car down at `state` (place: a frame for the body origin; vel; line_start_point; surface_flags) at rest:
// clears the impulses, wheel loads and gear state.
void CarBody::SetState(const CarPlace* state) {
    ValMatrix frame;
    RVec3 off;
    RVec3 rotated;
    force.x = 0.0f;
    force.y = 0.0f;
    force.z = 0.0f;
    torque.x = 0.0f;
    torque.y = 0.0f;
    torque.z = 0.0f;
    ClearImpulses();
    ClearCarStuck(this);
    frame = state->place;
    ScaleVector(&off, offset, -1.0f);
    MulVecM(&rotated, &off, &frame.rot);
    AddVec3(&frame.pos, frame.pos, rotated);
    mtx = frame;
    Transform();
    block.vel.x = state->vel.x;
    block.vel.y = state->vel.y;
    block.vel.z = state->vel.z;
    vel.x = state->vel.x;
    vel.y = state->vel.y;
    vel.z = state->vel.z;
    avel.x = 0.0f;
    avel.y = 0.0f;
    avel.z = 0.0f;
    forwardSpeed = driven_wheel_speed = PSVECDotProduct(&vel, &mtx.rot.z);
    air_speed = speed = PSVECMag(&vel);
    accel.x = 0.0f;
    accel.y = 0.0f;
    accel.z = 0.0f;
    push.x = 0.0f;
    push.y = 0.0f;
    push.z = 0.0f;
    *hint = state->surface_flags;
    GroundUpdateHeightHint(hint, frame.pos.x, frame.pos.z);
    gCarGears[index].Clear(index);
    f32 speed = driven_wheel_speed;
    ResetMassListCar(index, &frame, speed);
    ResetCarLineFollowers(index, 0, state->line_start_point);
    for (int i = 0; i < nAdded; i++) {
        Shape(i)->InvalidatePosition();
    }
    for (int w = 0; w < 4; w++) {
        wheels[w].angularSpeed = 0.0f;
        wheels[w].comp = 0.0f;
    }
    BuildSpringSystem(this);
    air_spin_direction = 0;
    spin_left_input_time = 0.0f;
    spin_right_input_time = 0.0f;
    spin_passed_half_turn = 0;
    placement_serial++;
    StartCameraTransition(this);
}

void MarkCarPlacementTime(CarBody* car) { car->placement_time = PhysicsTime(); }

void StartCarDriveBoost(CarBody* car, f32 duration) {
    car->driveBoostActive = 1;
    f32 m = car->look.boost_duration_factor * GetDriveBoostScale();
    car->boostTime = car->setupA.jbTime * Lerp(m, driveTune.fullBoostTime, duration);
}

int HasCarReachedJumpAirTime(CarBody* car) { return car->airTime > driveTune.minJumpAirTime; }

void StartCarTurbo(CarBody* car) {
    if (!IsCarFinished(car->index)) {
        car->turboTimeLeft = gTurboTimes.a;
        car->car_sound->QueueInvulnerableSound();
    }
}

void StartCarSpinout(CarBody* car) { car->spinout_time_left = 4.0f; }

// Re-applies the tuned body setup (mass, inertia, elements, gearing) after a change.
void ApplyCarSetup(CarBody* car) {
    if (car->state_block) {
        CopyCarStateBlock(car->state_block, &car->state);
        RestoreDamageState(car, &car->state);
        if (car->state.damage_state < 9 && car->src->IsImpaired()) {
            DebugPrint("car: unimpairing car %d", car->index);
            car->src->ClearImpaired();
            RestoreCarDamage(car);
        }
    }
    car->offset.x = car->setupA.modelOffset.x;
    car->offset.y = car->setupA.modelOffset.y;
    car->offset.z = car->setupA.modelOffset.z;
    car->CollVolume::PostUpdate();
    car->SetMass(car->setupA.mass / 0.4545f, car->setupA.mx / (0.4545f * 0.305f * 0.305f),
                 car->setupA.my / (0.4545f * 0.305f * 0.305f), car->setupA.mz / (0.4545f * 0.305f * 0.305f));
    car->mass = car->setupA.mass;
    car->invMass = 1.0f / car->setupA.mass;
    ApplyCarSetupToPhysics(car->index, &car->setupA);
    gCarElems[car->index].Fetch(car->index);
    gCarGears[car->index].Fetch(car->index);
}

// Registers the body's tunables (mass, moments, power, geometry, springs, damping, tires) with a tuning menu.
void AddCarTuningEntries(CarBody* car, TweakVisitor* tune_sink) {
    CarSetup* body = &car->setupA;
    const char* meters = " m";
    const char* kilograms = " kg";
    const char* inertia_units = " kg m2";
    const char* spring_units = " N/m";
    const char* damping_units = " N-s/m";
    tune_sink->Add("Mass", &body->mass, kilograms, 100.0f, 5000.0f, 50.0f);
    tune_sink->Add("Yaw Moment", &body->my, inertia_units, 100.0f, 50000.0f, 50.0f);
    tune_sink->Add("Pitch Moment", &body->mx, inertia_units, 100.0f, 50000.0f, 50.0f);
    tune_sink->Add("Roll Moment", &body->mz, inertia_units, 100.0f, 50000.0f, 50.0f);
    tune_sink->Add("Engine Power", &car->look.engine_power_factor, "", 0.1f, 3.0f, 0.05f);
    tune_sink->Add("Final Drive", &body->finalDrive, "", 0.5f, 6.0f, 0.05f);
    tune_sink->Add("Speed Limiter", &car->speed_limit, " m/s", 10.0f, 200.0f, 1.0f);
    tune_sink->Add("Wheelbase", &body->wheelbase, meters, 0.1f, 5.0f, 0.01f);
    tune_sink->Add("Front Track", &body->ftrack, meters, 0.1f, 5.0f, 0.01f);
    tune_sink->Add("Rear Track", &body->rtrack, meters, 0.1f, 5.0f, 0.01f);
    tune_sink->Add("CG Height", &body->collideCmHeight, meters, -1.0f, 1.0f, 0.01f);
    tune_sink->Add("Front Height", &body->wheels[0].rideHeight, meters, 0.0f, 1.0f, 0.01f);
    tune_sink->Add("Rear Height", &body->wheels[2].rideHeight, meters, 0.0f, 1.0f, 0.01f);
    tune_sink->Add("Front Springs", &body->wheels[0].spring, spring_units, 1000.0f, 50000.0f, 500.0f);
    tune_sink->Add("Rear Springs", &body->wheels[2].spring, spring_units, 1000.0f, 50000.0f, 500.0f);
    tune_sink->Add("Front Damping", &body->wheels[0].rebound, damping_units, 500.0f, 10000.0f, 50.0f);
    tune_sink->Add("Rear Damping", &body->wheels[2].rebound, damping_units, 500.0f, 10000.0f, 50.0f);
    tune_sink->Add("Tire Grip", &body->grip, " G", 0.1f, 3.0f, 0.1f);
    tune_sink->Add("Tire Slip", &body->slip, "", 0.1f, 6.0f, 0.1f);
}

// Loads car->mesh from cfg->xrayMesh, with a body particle system when it has verts and an aerial one when it has
// nAerials (each 0 otherwise); with no xrayMesh named, all three are 0.
void LoadCarBodyMesh(CarBody* car, const CarDesc* cfg) {
    if (cfg->xrayMesh[0]) {
        CarMesh* m = LoadCarMesh(cfg->xrayMesh);
        car->mesh = m;
        if (m->nVerts > 0) {
            car->body_particle_system = CreatePSysObjFromDesc(m);
        } else {
            car->body_particle_system = 0;
        }
        s32 n = car->mesh->nAerials;
        if (n > 0) {
            car->aerialSys = CreatePSysObj(n * 2, n, n);
        } else {
            car->aerialSys = 0;
        }
    } else {
        car->mesh = 0;
        car->body_particle_system = 0;
        car->aerialSys = 0;
    }
}

void FreeCarFlappingParts(CarBody* car) {
    if (car->aerialSys) {
        DeletePSysObj(car->aerialSys);
    }
    if (car->body_particle_system) {
        DeletePSysObj(car->body_particle_system);
    }
    if (car->mesh) {
        ReleaseCarMesh(car->mesh);
    }
}

// Builds the body's spring system: per attachment point a pinned particle and a free one, joined by an edge.
void BuildSpringSystem(CarBody* car) {
    if (car->body_particle_system) {
        InitPSysFromDesc(car->body_particle_system, car->mesh, &car->world);
    }
    if (car->aerialSys) {
        PanelVert verts[8];
        PEdgeDesc edges[4];
        PPinDesc pins[4];
        int edge_count, pin_count;
        pin_count = edge_count = car->mesh->nAerials;
        int vertex_count = pin_count * 2;
        for (int i = 0; i < car->mesh->nAerials; i++) {
            const RVec3& pos = car->world.pos;
            verts[i * 2].pos.x = pos.x;
            verts[i * 2].pos.y = pos.y;
            verts[i * 2].pos.z = pos.z;
            verts[i * 2].mass = 1.0f;
            verts[i * 2].collision_radius = 0.5f;
            verts[i * 2 + 1] = verts[i * 2];
            edges[i].a = i * 2;
            edges[i].b = i * 2 + 1;
            edges[i].extra = 0.0f;
            edges[i].stiff = 1.0f - car->mesh->aerials[i].flexibility;
            pins[i].idx = i * 2;
            pins[i].mtx = &car->world;
            pins[i].at = 0;
        }
        InitPSys(car->aerialSys, vertex_count, verts, edge_count, edges, pin_count, pins);
    }
}

// Feeds the flapping parts (body_particle_system for the flags, aerialSys for the aerials) their wind and motion
// input.
void UpdateFlappingParts(CarBody* car) {
    RVec3 gravity(0.0f, -10000.0f, 0.0f);
    RVec3 up(0.0f, 1.0f, 0.0f);
    RVec3 zero(0.0f, 0.0f, 0.0f);
    if (car->body_particle_system) {
        f32 t = PhysicsTime();
        RVec3 wind(1681.65f * (fmodf(t, 0.16f) - 0.08f), 1954.35f * (fmodf(t, 0.14f) - 0.07f),
                  1363.5f * (fmodf(t, 0.2f) - 0.1f));
        StepPSysWithForce(car->body_particle_system, gravity, up, wind, zero);
    }
    if (car->aerialSys) {
        RVec3 v;
        ScaleVector(&v, car->vel, -227.25f);
        StepPSysWithForce(car->aerialSys, gravity, up, v, zero);
    }
}

// Copies the flapping parts' simulated points (body_particle_system flag, aerialSys aerial) into the draw state's
// meshPoints in body space, then pins the four wheel points at the suspension heights.
void FillCarFlappingParts(CarBody* car, CarDrawState* draw_state) {
    if (car->body_particle_system) {
        RVec3* pos = 0;
        RVec3* old = 0;
        s32 n = 0;
        GetPSysParticles(car->body_particle_system, &n, &pos, &old);
        for (int i = 0; i < car->mesh->count; i++) {
            CarMesh* d = car->mesh;
            const ValMatrix& world = car->world;
            InverseTransformPoint(draw_state->meshPoints + (d->first + i), pos[d->vert[i]], &world);
        }
    }
    if (car->aerialSys) {
        RVec3* pos = 0;
        RVec3* old = 0;
        s32 n = 0;
        GetPSysParticles(car->aerialSys, &n, &pos, &old);
        for (int i = 0; i < car->mesh->nAerials; i++) {
            CarMesh* d = car->mesh;
            const ValMatrix& world = car->world;
            InverseTransformPoint(draw_state->meshPoints + d->aerials[i].point, pos[i * 2 + 1], &world);
        }
    }
    CrossSet* x = 0;
    GetMassListCx(car->index, &x);
    GVec4 h(x->wheel_radii);
    for (int i = 0; i < sizeof(h) / sizeof(f32); i++) {
        f32 y = car->suspension_y_offset + (draw_state->wheels[i].pos.y + h[i]);
        RVec3* o = &draw_state->meshPoints[car->mesh->wheelPoint[i]];
        o->Set(0.0f, y, 0.0f);
    }
    draw_state->nMeshPoints = car->mesh->nPoints;
}

void SetCarSteering(CarBody* car, f32 steer) { car->steerInput = steer; }

void SetCarSteerInput(CarBody* car, f32 steer) { car->steerInput = steer; }

void SetCarThrottle(CarBody* car, f32 throttle) { car->throttleInput = throttle; }

void SetCarBrake(CarBody* car, f32 brake) { car->brake_input = brake; }

void SetCarClutchEngagement(CarBody* car, f32 engagement) { car->clutch_engagement = engagement; }

void SetCarHandbrake(CarBody* car, f32 handbrake) { car->handbrake_input = handbrake; }

void RequestCarGear(CarBody* car, s32 gear) { gCarGears[car->index].request = gear; }

void RequestCarAutoShift(CarBody* car) { gCarGears[car->index].request = -10; }

void RequestAiCarAutoShift(CarBody* car) { gCarGears[car->index].request = -10; }

void SetCarBoostHeld(CarBody* car, int v) { car->boostHeld = v; }

void SetCarPitchInput(CarBody* car, f32 pitch) { car->pitchInput = pitch; }

void SetCarRollInput(CarBody* car, f32 roll) { car->rollInput = roll; }

f32 GetCarBounceX(CarBody*) { return 0.0f; }

f32 GetCarBounceY(CarBody*) { return 0.0f; }

f32 GetCarBounceZ(CarBody*) { return 0.0f; }

// C name: still address names (fn_XXXXXXXX); they can switch once they have real names.
extern "C" {
f32 fn_8018AE54(CarBody*) { return 0.0f; }

RVec3* fn_8018AE5C(CarBody*) {
    static RVec3 s;
    return &s;
}
}

f32 GetTreeHitImpulseScale(CarBody* car) {
    if (GetPhysicsRaceOpts()->type == kEventCrush) {
        return 0.15f;
    }
    if (car->IsTurboOn()) {
        return 0.15f;
    }
    if (car->mass > Lb(3000.0f)) {
        return 0.15f;
    }
    return 0.5f;
}

void CarBody::Lap(void) {
    }

// Clears a wheel's detached flag and returns its saved radius. /* Helper name unproven */
static inline f32 CbReattach(CbWheel* w) {
    w->flags &= ~8;
    return w->radius;
}

// Puts the car back in one piece: restores its damage state (car->saved while IsReplayPlaying), reattaches the
// wheels (and their cross-link radii, toe and camber), clears the damage, spinout, stall and water state, and starts
// the wipers when precip is 1.
void RestoreCarDamage(CarBody* car) {
    RestoreDamageState(car, !IsReplayPlaying() ? &car->state : &car->saved);
    GVec4 load;
    for (int i = 0; i < 4; i++) {
        load[i] = CbReattach(&car->wheels[i]);
    }
    CrossSet* x;
    GetMassListCx(car->index, &x);
    x->wheel_radii = MVec4(load.x, load.y, load.z, load.w);
    x->toe_offsets = MVec4(0.0f, 0.0f, 0.0f, 0.0f);
    x->camber_angles = MVec4(0.0f, 0.0f, 0.0f, 0.0f);
    if (car->damaged_wheel >= 0) {
        car->damaged_wheel = -1;
    }
    car->damage_model_flags = 0;
    if (GetWeatherDef()->precip == 1) {
        StartCarWipers(car);
    }
    car->spinout_time_left = 0.0f;
    car->stallTime = 0.0f;
    car->timeInWater = 0.0f;
}

s32 GetCarGear(CarBody* body) { return gCarGears[body->index].gear; }

u32 GetCarGearCount(CarBody* car) { return gCarGears[car->index].count; }

void CarBody::OnHit(const RVec3* a, const RVec3* b, int c, void* d) {
    RigidBody::OnHit(a, b, c, d);
    last_hit_time = PhysicsTime();
}

void SetCarLink(CarBody* car, u32 v) { car->link = v; }

// A quantized value v (0..q) back to lo..hi.
static inline f32 PkUnpack(u32 v, f32 q, f32 lo, f32 hi) { return LerpRange(0.0f, q, lo, hi, v); }

static inline void PkCopy(void* dst, const void* src, int n) {
    u8* dst_byte = (u8*)dst;
    const u8* src_byte = (const u8*)src;
    while (--n >= 0) {
        *dst_byte++ = *src_byte++;
    }
}

// CarBody::ApplyPackets: applies a state packet interpolated between `cur` and `prev` (t = 0 is cur): the rigid body
// part, engine speed, steering, pedals, gear and the four wheels (suspension travel, angle with 2 pi wrap, angular speed, compression,
// flags), then the ground lookup at prev's position. Both sizes read are 0x44 bytes.
void CarBody::ApplyPackets(const RPacket* cur_, const RPacket* prev_, f32 t, s32* cur_size, s32* prev_size) {
    const CbPacket* cur = (const CbPacket*)cur_;
    const CbPacket* prev = (const CbPacket*)prev_;
    int teleport = (prev->flags >> 9) & 1;
    // Apply rigid-body pose packets (skipping interpolation on teleport) and blend RPM, steering, and pedals.
    if (teleport) {
        RigidBody::ApplyPackets(cur_, cur_, t, cur_size, prev_size);
    } else {
        RigidBody::ApplyPackets(cur_, prev_, t, cur_size, prev_size);
    }
    speed = driven_wheel_speed = forwardSpeed = PSVECMag(&vel);
    f32 v0 = PkUnpack(prev->rpm, 65535.0f, -2000.0f, 12000.0f);
    f32 v1 = PkUnpack(cur->rpm, 65535.0f, -2000.0f, 12000.0f);
    engineRpm = Lerp(v1, v0, t);
    v0 = PkUnpack(prev->steer, 255.0f, -1.2f, 1.2f);
    v1 = PkUnpack(cur->steer, 255.0f, -1.2f, 1.2f);
    steerInput = steerAmount = Lerp(v1, v0, t);
    if (cur->boost) {
        f32 boost;
        if (teleport) {
            boost = PkUnpack(cur->boost, 255.0f, 0.0f, 1.0f);
        } else {
            v0 = PkUnpack(prev->boost, 255.0f, 0.0f, 1.0f);
            v1 = PkUnpack(cur->boost, 255.0f, 0.0f, 1.0f);
            boost = Lerp(v1, v0, t);
        }
    }
    f32 steer = steerAmount * wheel_lock;
    wheels[2].steer = 0.0f;
    wheels[3].steer = 0.0f;
    drive_brake = 1.0f;
    wheels[1].steer = wheels[0].steer = steer;
    clutch_engagement = 1.0f;
    v0 = PkUnpack(prev->throttle, 255.0f, 0.0f, 1.0f);
    v1 = PkUnpack(cur->throttle, 255.0f, 0.0f, 1.0f);
    SetCarThrottle(this, Lerp(v1, v0, t));
    v0 = PkUnpack(prev->brake, 255.0f, 0.0f, 1.0f);
    v1 = PkUnpack(cur->brake, 255.0f, 0.0f, 1.0f);
    SetCarBrake(this, Lerp(v1, v0, t));
    packet_flags = cur->flags | prev->flags;
    boostHeld = (cur->flags >> 8) & 1;
    CbWheel* w = wheels;
    const u8* cur_wheel = cur->wheel[0];
    const u8* prev_wheel = prev->wheel[0];
    // For all four wheels, unpack and interpolate suspension travel, wrapped angle, angular speed and compression, and copy the flags.
    for (int i = 0; i < 4; i++) {
        f32 s0 = PkUnpack(prev_wheel[2], 255.0f, 0.0f, 2.0f);
        f32 s1 = PkUnpack(cur_wheel[2], 255.0f, 0.0f, 2.0f);
        w->prevSuspensionTravel = w->suspensionTravel = Lerp(s1, s0, t);
        f32 a1 = PkUnpack(cur_wheel[0], 255.0f, -2.0f * M_PI, 2.0f * M_PI);
        f32 a0 = PkUnpack(prev_wheel[0], 255.0f, -2.0f * M_PI, 2.0f * M_PI);
        if (a0 > a1) {
            if (a0 - a1 > M_PI) {
                a1 += 2.0f * M_PI;
            }
        } else if (a1 - a0 > M_PI) {
            a0 += 2.0f * M_PI;
        }
        w->angle = Lerp(a1, a0, t);
        f32 l0 = PkUnpack(prev_wheel[1], 255.0f, -100.0f, 100.0f);
        f32 l1 = PkUnpack(cur_wheel[1], 255.0f, -100.0f, 100.0f);
        w->angularSpeed = Lerp(l1, l0, t);
        f32 k0 = PkUnpack(prev_wheel[3], 255.0f, 0.0f, 10.0f);
        f32 k1 = PkUnpack(cur_wheel[3], 255.0f, 0.0f, 10.0f);
        u8 wheel_flags = cur_wheel[4];
        w->comp = Lerp(k1, k0, t);
        w->flags = wheel_flags;
        w->sound = 1;
        w->grounded = wheel_flags & 1;
        w++;
        cur_wheel += 5;
        prev_wheel += 5;
    }
    // Sync gear, ideal-line progress, packet byte sizes, and ground height hint from the packet.
    CarGear* rec = &gCarGears[index];
    rec->gear = cur->gear;
    rec->request = cur->gear;
    ilpos = cur->ilpos;
    *prev_size = 0x44;
    *cur_size = 0x44;
    f32 x, z;
    PkCopy(&x, &prev->pos.x, 4);
    PkCopy(&z, &prev->pos.z, 4);
    GroundUpdateHeightHint(hint, x, z);
}

// Quantises x from [lo, hi] to 0..range (rounded).
static inline int Pack(f32 x, f32 lo, f32 hi, f32 range) {
    return (int)(0.5f + LerpRange(lo, hi, 0.0f, range, x));
}


// Writes the car's state into a network/replay packet: rpm, steer, throttle and brake (once for the car), the boost
// (always full), the ideal line position, the flags and gear, then per wheel its angle, angular speed, suspension travel, compression and
// flags (| 1 when it is grounded).
s32 CarBody::FillPacket(RPacket* pk_) {
    CbPacket* pk = (CbPacket*)pk_;
    RigidBody::FillPacket(pk_);
    pk->rpm = Pack(this->engineRpm, -2000.0f, 12000.0f, 65535.0f);
    pk->steer = Pack(this->steerAmount, -1.2f, 1.2f, 255.0f);
    pk->throttle = Pack(this->drive_throttle, 0.0f, 1.0f, 255.0f);
    pk->brake = Pack(this->brake_input, 0.0f, 1.0f, 255.0f);
    // The boost is always sent as full.
    f32 boost = 1.0f;
    int packed_boost = 0.5f + Lerp(0.0f, 255.0f, boost);
    pk->boost = packed_boost;
    IdealFollower* follower = this->src->Ideal();
    pk->ilpos = GetAbsoluteIlpos(follower, &follower->il);
    if (pk->boost == 0) {
        pk->boost = 1;
    }
    pk->flags = this->packet_flags;
    pk->gear = gCarGears[this->index].gear;
    CbWheel* w = wheels;
    u8* out = pk->wheel[0];
    for (int i = 0; i < 4; i++) {
        u32 flags = w->flags;
        if (w->grounded) {
            flags |= 1;
        }
        out[2] = Pack(w->suspensionTravel, 0.0f, 2.0f, 255.0f);
        out[0] = Pack(w->angle, -2.0f * M_PI, 2.0f * M_PI, 255.0f);
        out[1] = Pack(w->angularSpeed, -100.0f, 100.0f, 255.0f);
        out[3] = Pack(w->comp, 0.0f, 10.0f, 255.0f);
        out[4] = flags;
        w++;
        out += 5;
    }
    return 0x44;
}

void CarBody::Notify(const RVec3* v, const RVec3* at, int kind, void* c, void* by) {
    ValMatrix m;
    m.Identity();
    if (body_particle_system) {
        DrawPSysSticks(body_particle_system, &m);
    }
}

// Does nothing when the scale is unchanged. Otherwise scales the body shape and rebuilds setupA from setupB: mx, my
// and mz by scale squared; the wheelbase, tracks, collideCmHeight and ride heights by scale; then applies the setup.
void SetCarBodyScale(CarBody* car, f32 scale) {
    if (FAbs(car->scale - scale) <= FLT_EPSILON) {
        return;
    }
    car->scale = scale;
    ScaleSphereGroup(car->body_shape, car->scale);
    f32 k = car->scale;
    f32 k2 = Sq(k);
    car->setupA.mx = car->setupB.mx * k2;
    car->setupA.my = car->setupB.my * k2;
    car->setupA.mz = car->setupB.mz * k2;
    car->setupA.wheelbase = car->setupB.wheelbase * k;
    car->setupA.ftrack = car->setupB.ftrack * k;
    car->setupA.rtrack = car->setupB.rtrack * k;
    car->setupA.collideCmHeight = car->setupB.collideCmHeight * k;
    for (int i = 0; i < 4; ++i) {
        car->setupA.wheels[i].rideHeight = k * car->setupB.wheels[i].rideHeight;
    }
    ApplyCarSetup(car);
}

void SetDefaultCarModelMask(u32* flags) { *flags = 0x0FF807FF; }

int CarBodyModeKey(int key) { return 0; }

void CarBodyModeDraw(void) {}

void CarBody::Update(void) {
    }

s32 CarBody::GetPacketSize(const RPacket* pk) { return sizeof(CbPacket); }
